# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run in the Display Center's virtual environment by test_display_center.py.

Starts lamssDC_server on free ports (with no MOOSDB to talk to), fetches the page, then sends a
btr_plot json_item and plot_data from a fake plot client and checks that a web client receives
both, with their target_id, as the page's server-sent.js expects them."""

import asyncio
import json
import socket
import subprocess
import sys
import tempfile
import time
import urllib.request
from pathlib import Path

import numpy as np
from websockets.asyncio.client import connect

from lamss_display.uPlot.btr_plot import BTRPlot


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def synthetic_btr(target_id):
    """A BTRPlot with 20 frames of 47 beams, built without connecting to a MOOSDB."""
    plot = BTRPlot.__new__(BTRPlot)
    plot.cfg = {"min_angle": 0, "max_angle": 180, "hist_length": 100, "target_id": target_id}
    plot.moos_time = 1.7e9
    plot.btr_count = 20
    plot.bstat = 2
    plot.got_btr = True
    angles = np.linspace(0, 180, 47)
    plot.abhm = list(angles)
    plot.btr_data = {"frame": list(range(20)), "time": list(range(20)),
                     "vals": [list(60 + 10 * np.exp(-((angles - 90 - k) ** 2) / 50)) for k in range(20)]}
    plot.brg_data = {"frame": [5, 10], "vals": [95.0, 100.0]}
    return plot


def get(url):
    with urllib.request.urlopen(url, timeout=5) as response:
        return response.status, response.read().decode(errors="replace")


async def receive(ws, prefix, target_id, timeout=10):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        message = await asyncio.wait_for(ws.recv(), end - time.monotonic())
        if message.startswith(prefix):
            item = json.loads(message[len(prefix):].replace("NaN", "null"))
            if item.get("target_id") == target_id:
                return item
    raise AssertionError(f"no {prefix} message for {target_id}")


async def relay(ws_port):
    url = f"ws://localhost:{ws_port}"
    async with connect(url) as web, connect(url) as uplot:
        await web.send("web_client")
        await uplot.send("uplot_client")
        await uplot.send("check")
        await uplot.send("btr_plot")
        await asyncio.sleep(0.5)

        item = synthetic_btr("plot_btr1").make_plots()
        assert item["target_id"] == "plot_btr1"
        await uplot.send(json.dumps(item))
        received = await receive(web, "bokeh: ", "plot_btr1")
        assert received["doc"]["roots"], "json_item without roots"

        await uplot.send(json.dumps(synthetic_btr("plot_uvis2").make_plot_data()))
        received = await receive(web, "plot_data: ", "plot_uvis2")
        assert len(received["data"]["btr_lines"]["ynet"]) == 47

    # a page opened later gets the last plot of each target
    async with connect(url) as late:
        await late.send("web_client")
        await receive(late, "bokeh: ", "plot_btr1")
        await receive(late, "plot_data: ", "plot_uvis2")


def main():
    http_port, ws_port, moos_port = free_port(), free_port(), free_port()
    with tempfile.TemporaryDirectory() as tmp:
        config = Path(tmp) / "check.moos"
        config.write_text(f"ServerHost = localhost\nServerPort = {moos_port}\nCommunity = check\n\n"
                          "ProcessConfig = lamssDC_server\n{\n  address = localhost\n"
                          f"  ws_port = {ws_port}\n  http_port = {http_port}\n"
                          "  platforms = resolution,macrura\n}\n")
        server = subprocess.Popen([sys.executable, "-m", "lamss_display.lamssDC_server.lamssDC_server",
                                   str(config)], cwd=tmp, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT)
        try:
            page = None
            for _ in range(100):
                try:
                    status, page = get(f"http://localhost:{http_port}/")
                    break
                except OSError:
                    time.sleep(0.1)
            assert page is not None, "the page is not served"
            assert status == 200
            for div in ("plot_btr1", "plot_tloss1", "plot_uvis1", "plot_uvis2", "plot_uvis3"):
                assert f'id="{div}"' in page, div
            status, script = get(f"http://localhost:{http_port}/config.js")
            assert status == 200 and f'"ws_port": {ws_port}' in script and '"macrura"' in script
            import bokeh
            status, bokehjs = get(f"http://localhost:{http_port}/bokeh/bokeh-api.min.js")
            assert status == 200 and bokeh.__version__ in bokehjs
            asyncio.run(relay(ws_port))
        finally:
            server.terminate()
            output = server.communicate(timeout=10)[0].decode(errors="replace")
            if sys.exc_info()[0] is not None:
                print(output[-3000:])
    print("display center check passed")


if __name__ == "__main__":
    main()
