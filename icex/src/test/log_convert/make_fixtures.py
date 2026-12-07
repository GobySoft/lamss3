#!/usr/bin/env python3
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes this test's fixtures from the decompressed ICEX 2020 topside .goby logs.

usage: make_fixtures.py <dir with <session>.goby> <output dir>
"""
import collections
import struct
import sys
import zlib

from google.protobuf import descriptor_pb2, descriptor_pool, message_factory, text_format

SESSIONS = ["20200310T173011", "20200310T183215", "20200310T204450", "20200310T232646",
            "20200311T184943", "20200311T230306"]
FILE_DESC_GROUP = "goby::log::ProtobufFileDescriptor"


def entries(path):
    buf = open(path, "rb").read()
    version = struct.unpack(">I", buf[:4])[0]
    assert version == 2, f"{path}: log version {version}"
    pos, groups, types = 4, {}, {}
    while pos < len(buf):
        assert buf[pos:pos + 4] == b"GBY3"
        size = struct.unpack(">I", buf[pos + 4:pos + 8])[0]
        scheme, gi, ti = struct.unpack(">HHH", buf[pos + 8:pos + 14])
        data = buf[pos + 14:pos + 4 + size]
        crc = struct.unpack(">I", buf[pos + 4 + size:pos + 8 + size])[0]
        assert crc == zlib.crc32(buf[pos:pos + 4 + size]) & 0xFFFFFFFF
        pos += 8 + size
        if scheme in (0xFFFF, 0xFFFE):
            name = data[2:].decode()
            (groups if scheme == 0xFFFF else types)[(struct.unpack(">H", data[:2])[0],
                                                    gi if scheme == 0xFFFF else ti)] = name
            continue
        yield scheme, groups[(scheme, gi)], types[(scheme, ti)], data


def descriptor_set(path):
    files = collections.OrderedDict()
    for scheme, g, t, data in entries(path):
        if g == FILE_DESC_GROUP:
            f = descriptor_pb2.FileDescriptorProto()
            f.ParseFromString(data)
            files[f.name] = f
    ordered, done = descriptor_pb2.FileDescriptorSet(), set()

    def add(name):
        if name in done:
            return
        for d in files[name].dependency:
            add(d)
        ordered.file.add().CopyFrom(files[name])
        done.add(name)

    for n in files:
        add(n)
    return ordered


# (group, type): how many samples, and which to prefer
SAMPLES = {
    ("lamss::moos::LAMSS_STATUS_IN", "LAMSS_STATUS"): 3,
    ("lamss::icex::acomms_queue_receive", "LAMSS_CONTACT"): 2,
    ("lamss::icex::acomms_queue_receive", "VIEW_POINT"): 1,
    ("lamss::icex::acomms_queue_receive", "VIEW_POLYGON"): 1,
    ("lamss::icex::acomms_queue_receive", "VIEW_SEGLIST"): 1,
    ("lamss::goby::pAcommsHandler_multiplex", "LAMSS_DEPLOY"): 1,
    ("lamss::objfunc_request", "ObjFuncRequest"): 1,
    ("lamss::objfunc_response", "ObjFuncResponse"): 1,
    ("lamss::icex::optimizer_data", "lamss.protobuf.ICEXOptimizerData"): 3,
    ("lamss::moos::NODE_REPORT", "lamss.protobuf.LegacyNodeReport"): 20,
}


def main():
    src, out = sys.argv[1], sys.argv[2]
    last = f"{src}/{SESSIONS[-1]}.goby"
    fds = descriptor_set(last)
    with open(f"{out}/icex20_descriptors.txt", "w") as f:
        f.write(text_format.MessageToString(fds))

    pool = descriptor_pool.DescriptorPool()
    for fd in fds.file:
        pool.Add(fd)

    def message(t, data):
        m = message_factory.GetMessageClass(pool.FindMessageTypeByName(t))()
        m.ParseFromString(data)
        return m

    counts = {s: collections.Counter() for s in SESSIONS}
    for s in SESSIONS:
        for scheme, g, t, data in entries(f"{src}/{s}.goby"):
            counts[s][(scheme, g, t)] += 1
    keys = sorted(set().union(*counts.values()), key=lambda k: (k[1], k[2]))
    with open(f"{out}/icex20_inventory.txt", "w") as f:
        f.write("# scheme\tgroup\ttype\t" + "\t".join(SESSIONS) + "\n")
        for k in keys:
            f.write(f"{k[0]}\t{k[1]}\t{k[2]}\t" + "\t".join(str(counts[s][k]) for s in SESSIONS)
                    + "\n")

    taken = collections.Counter()
    queue_ids = set()
    lines = []
    for scheme, g, t, data in entries(last):
        k = (g, t)
        if t == "goby.acomms.protobuf.QueueSize":
            m = message(t, data)
            if m.dccl_id in queue_ids:
                continue
            queue_ids.add(m.dccl_id)
        elif t == "goby.apps.moos.protobuf.pAcommsHandlerConfig":
            if taken[k]:
                continue
            full = message(t, data)
            m = message(t, b"")
            m.modem_id = full.modem_id
            for e in full.queue_cfg.message_entry:
                m.queue_cfg.message_entry.add(protobuf_name=e.protobuf_name, max_queue=e.max_queue)
            for e in full.translator_entry:
                m.translator_entry.add(protobuf_name=e.protobuf_name)
        elif k in SAMPLES:
            if taken[k] >= SAMPLES[k]:
                continue
            m = message(t, data)
            if t == "lamss.protobuf.ICEXOptimizerData" and not (
                    m.HasField("status") and m.HasField("predicted_performance") and m.actual_rx):
                continue
            if t == "lamss.protobuf.LegacyNodeReport" and not m.HasField("lat"):
                continue
        else:
            continue
        taken[k] += 1
        lines.append(f"{g}\t{t}\t{text_format.MessageToString(m, as_one_line=True)}\n")
    with open(f"{out}/icex20_samples.txt", "w") as f:
        f.writelines(lines)


if __name__ == "__main__":
    main()
