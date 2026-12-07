// node shot_liaison.js <liaison map url> <out.png>
// Sea Dragon's Liaison map framed like plot_session.py's figure, for the slide that sets them side by side.
const { chromium } = require('playwright');

const DATUM = { lat: 71.17733, lon: -142.40413 };
const EXTENT = { west: -1900, east: 2700, south: -1650, north: 1900 };
const HIDDEN_VEHICLES = /_track_|^hydrohole$/;
const HIDDEN_LAYERS = /^(Op area|Waypoints)$/;
// the plot's axes are 802x618 px; labels stay legible once the image shrinks to the slide
const SIZE = { width: 380, height: 293 }, PIXELS = 2000;

(async () => {
  const [url, out] = process.argv.slice(2);
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1400, height: 1100 }, deviceScaleFactor: PIXELS / SIZE.width });
  await page.goto(url, { waitUntil: 'load' });
  await page.waitForTimeout(5000);

  const trail = await page.locator('input[type=range]').boundingBox();
  await page.mouse.click(trail.x + trail.width - 2, trail.y + trail.height / 2);

  await page.getByText('Vehicles…', { exact: true }).click();
  await page.waitForTimeout(1500);
  await page.evaluate((hidden) => {
    for (const row of document.querySelectorAll('.Wt-dialog tr')) {
      const name = row.cells[0] && row.cells[0].innerText.trim();
      const shown = row.querySelector('input[type=checkbox]');
      const age = row.cells[5] && row.cells[5].querySelector('select');
      if (!name || !shown) continue;
      if (new RegExp(hidden).test(name) && shown.checked) shown.click();
      if (age) {
        age.value = [...age.options].find((o) => o.text === 'Off').value;
        age.dispatchEvent(new Event('change', { bubbles: true }));
      }
    }
  }, HIDDEN_VEHICLES.source);
  await page.waitForTimeout(800);
  await page.getByText('Close', { exact: true }).click();

  await page.evaluate(({ DATUM, EXTENT, SIZE, layers }) => {
    const style = document.createElement('style');
    // range circles from the recording share the Helm layer with the survey polygons
    style.textContent = '.leaflet-control-container { display: none !important; }'
      + ' .leaflet-overlay-pane path[stroke="#007fff"] { display: none !important; }';
    document.head.appendChild(style);
    const el = document.querySelector('.leaflet-container');
    Object.assign(el.style, { position: 'fixed', left: '0', top: '0', width: `${SIZE.width}px`, height: `${SIZE.height}px`, zIndex: 9999 });
    const map = el.wtObj.map;
    map.invalidateSize();
    for (const [name, layer] of Object.entries(map.gobyOverlays || {}))
      if (new RegExp(layers).test(name) && map.hasLayer(layer)) map.removeLayer(layer);
    map.options.zoomSnap = 0;
    const east = 111320 * Math.cos(DATUM.lat * Math.PI / 180), north = 111600;
    map.fitBounds([[DATUM.lat + EXTENT.south / north, DATUM.lon + EXTENT.west / east],
                   [DATUM.lat + EXTENT.north / north, DATUM.lon + EXTENT.east / east]], { animate: false });
  }, { DATUM, EXTENT, SIZE, layers: HIDDEN_LAYERS.source });
  await page.waitForTimeout(4000);
  await page.locator('.leaflet-container').screenshot({ path: out });
  await browser.close();
})();
