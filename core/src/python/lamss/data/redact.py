# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Line rules that remove credentials, addresses and account names from text logs, and the
independent, stricter scan that `lamss data verify` runs over what they produce.

Everything works on bytes: old alogs are not reliably UTF-8."""

from __future__ import annotations

import re
from dataclasses import dataclass, field

REDACTED = b"REDACTED"
ADDRESS_PLACEHOLDER = b"192.0.2.1"  # RFC 5737 documentation range

_CREDENTIAL_WORDS = (rb"passw(?:or)?d|passphrase|secret|token|api_?key|private_?key"
                     rb"|mysql_user|mysql_host|db_?user|db_?host|username")
_HOST_WORDS = rb"host|address|server_ip|ip_addr"
_KEEP_HOSTS = {b"localhost", b"127.0.0.1", b"0.0.0.0", b"::1", b""}

# a whole config line: the value runs to the end of the line
_CREDENTIAL_LINE = re.compile(
    rb"^(?P<key>\s*(?:#|//)?\s*[\w.]*(?:" + _CREDENTIAL_WORDS + rb")\w*\s*[:=]\s*)(?P<value>.*?)(?P<end>\s*)$",
    re.IGNORECASE)
# inside a log value: a quoted string or one token
_CREDENTIAL_INLINE = re.compile(
    rb"(?P<key>\b\w*(?:" + _CREDENTIAL_WORDS + rb")\w*\s*[:=]\s*)(?P<value>\"[^\"]*\"|[^\s,;:}]+)",
    re.IGNORECASE)
_HOST_LINE = re.compile(
    rb"^(?P<key>\s*(?:#|//)?\s*\w*(?:" + _HOST_WORDS + rb")\w*\s*[:=]\s*)(?P<value>.*?)(?P<end>\s*)$",
    re.IGNORECASE)
# not part of a longer dotted number
_ADDRESS = re.compile(rb"(?<![\w.$*/-])(?:\d{1,3}\.){3}\d{1,3}(?![\w.])")
# modem firmware versions, also when a frontseat relay turns the commas into colons
_FIRMWARE_VERSION = re.compile(rb"\$CAREV[,:][^*\s\"]*")
_HOME = re.compile(rb"/(?P<root>home|Users)/(?!user\b)[A-Za-z0-9_.-]+")
_WINDOWS_HOME = re.compile(rb"(?P<root>[A-Za-z]:\\(?:Users|Documents and Settings)\\)(?!user\b)[^\\\s\"]+",
                           re.IGNORECASE)
_EMAIL = re.compile(rb"[A-Za-z0-9._%+-]{2,}@(?:[A-Za-z0-9-]{2,}\.)+[A-Za-z]{2,}\b")


def _is_loopback(address: bytes) -> bool:
    return address.startswith(b"127.") or address in (b"0.0.0.0", b"255.255.255.255")


def _is_not_a_host(address: bytes) -> bool:
    """Loopback, broadcast and multicast groups (protocol defaults), and the placeholder."""
    first = int(address.split(b".")[0])
    return _is_loopback(address) or 224 <= first <= 239 or address.startswith(b"192.0.2.")


def _bare(value: bytes) -> bytes:
    return value.strip().strip(b"\"'")


def _quoted(value: bytes, replacement: bytes) -> bytes:
    stripped = value.strip()
    if len(stripped) >= 2 and stripped[:1] == stripped[-1:] and stripped[:1] in (b'"', b"'"):
        return stripped[:1] + replacement + stripped[:1]
    return replacement


@dataclass
class Redactor:
    """Built-in rules plus a cruise's own `redact` patterns; counts what each rule changed."""

    extra: list[tuple[re.Pattern, bytes]] = field(default_factory=list)
    counts: dict[str, int] = field(default_factory=dict)

    def _count(self, rule: str, n: int = 1):
        if n:
            self.counts[rule] = self.counts.get(rule, 0) + n

    def line(self, line: bytes) -> bytes:
        for pattern, replacement in self.extra:
            line, n = pattern.subn(replacement, line)
            self._count("cruise rule " + pattern.pattern.decode(errors="replace"), n)

        m = _CREDENTIAL_LINE.match(line)
        if m:
            if _bare(m["value"]) not in (b"", REDACTED):
                line = m["key"] + _quoted(m["value"], REDACTED) + m["end"]
                self._count("credential")
        else:
            def credential(m):
                if _bare(m["value"]) in (b"", REDACTED):
                    return m[0]
                self._count("credential")
                return m["key"] + _quoted(m["value"], REDACTED)
            line = _CREDENTIAL_INLINE.sub(credential, line)

        m = _HOST_LINE.match(line)
        if m:
            value = _bare(m["value"])
            if (value.lower() not in _KEEP_HOSTS and value != REDACTED and not value.isdigit()
                    and value.lower() not in (b"true", b"false")):
                line = m["key"] + _quoted(m["value"], REDACTED) + m["end"]
                self._count("host")

        if b"." in line:
            versions = [m.span() for m in _FIRMWARE_VERSION.finditer(line)]

            def address(m):
                if _is_not_a_host(m[0]) or any(a <= m.start() < b for a, b in versions):
                    return m[0]
                self._count("address")
                return ADDRESS_PLACEHOLDER
            line = _ADDRESS.sub(address, line)
        if b"/" in line:
            line, n = _HOME.subn(rb"/\g<root>/user", line)
            self._count("home directory", n)
        if b"\\" in line:
            line, n = _WINDOWS_HOME.subn(rb"\g<root>user", line)
            self._count("home directory", n)
        if b"@" in line:
            line, n = _EMAIL.subn(lambda m: m[0] if m[0].endswith(b"example.com") else b"user@example.com", line)
            self._count("e-mail", n)
        return line


# --- verify: independent of the rules above, so a gap in one is caught by the other ---

_V_ADDRESS = re.compile(rb"(?<![\w.])(?:\d{1,3}\.){3}\d{1,3}(?![\w.])")
_V_ALLOWED_ADDRESS_CONTEXT = [_FIRMWARE_VERSION]
_V_CREDENTIAL = re.compile(rb"\b\w*(?:" + _CREDENTIAL_WORDS + rb")\w*\s*[:=]\s*(?P<value>\"[^\"]*\"|\S+)",
                           re.IGNORECASE)
_V_PRIVATE_KEY = re.compile(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----")
_V_HOME = re.compile(rb"/(?:home|Users)/(?P<name>[A-Za-z0-9_.-]+)")
_V_AWS_KEY = re.compile(rb"\b(?:AKIA|ASIA)[0-9A-Z]{16}\b")


@dataclass
class Finding:
    path: str
    line: int
    rule: str  # never the matched text: findings are printed and the text may be a secret


class Scanner:
    def __init__(self, literals: list[bytes] | None = None, allow: list[str] | None = None):
        self.literals = [s for s in (literals or []) if len(s) >= 4]
        self.allow = _V_ALLOWED_ADDRESS_CONTEXT + [re.compile(a.encode()) for a in (allow or [])]

    def line(self, line: bytes) -> list[str]:
        rules = []
        if b"." in line:
            masked = line
            for allowed in self.allow:
                masked = allowed.sub(b"", masked)
            for m in _V_ADDRESS.finditer(masked):
                if not _is_not_a_host(m[0]):
                    rules.append("address")
                    break
        for m in _V_CREDENTIAL.finditer(line):
            value = m["value"].strip(b"\"',;")
            if value and value != REDACTED:
                rules.append("credential")
                break
        if b"@" in line:
            for m in _EMAIL.finditer(line):
                if not m[0].endswith(b"example.com"):
                    rules.append("e-mail")
                    break
        if b"/" in line:
            if any(m["name"] != b"user" for m in _V_HOME.finditer(line)):
                rules.append("home directory")
        if b"\\" in line and _WINDOWS_HOME.search(line):
            rules.append("home directory")
        if b"-----BEGIN" in line and _V_PRIVATE_KEY.search(line):
            rules.append("private key")
        if _V_AWS_KEY.search(line):
            rules.append("access key id")
        if any(s in line for s in self.literals):
            rules.append("literal")
        return rules


def harvest_secrets(line: bytes) -> list[bytes]:
    """Credential values in an original file, so verify can look for them in the scrubbed copy."""
    found = []
    for pattern in (_CREDENTIAL_LINE, _CREDENTIAL_INLINE):
        for m in (pattern.finditer(line) if pattern is _CREDENTIAL_INLINE else [pattern.match(line)]):
            if m:
                value = m["value"].strip().strip(b"\"'")
                if (len(value) >= 4 and value != REDACTED and value.lower() not in _KEEP_HOSTS
                        and not _is_loopback(value)):
                    found.append(value)
    return sorted(set(found))
