"""Offline tests for the actual Android map page. Run with Python Playwright and Chrome."""
from collections import Counter
from datetime import datetime, timedelta, timezone
from pathlib import Path
from shutil import which
from urllib.parse import parse_qs, urlsplit

from playwright.sync_api import sync_playwright

assets = Path(__file__).resolve().parents[1] / "android/app/src/main/assets"
origin = "https://appassets.androidplatform.net"
tile = (assets / "leaflet/images/marker-icon.png").read_bytes()
counts = Counter()
errors = []
mode = "offline"


def respond(route):
    url = urlsplit(route.request.url)
    counts[url.hostname] += 1
    if url.hostname == "appassets.androidplatform.net":
        if url.path == "/station":
            lon = float(parse_qs(url.query)["lon"][0])
            if lon > -80:
                return route.fulfill(body="null", content_type="application/json")
            west = ["KEVX", 30565030, -85921660, 50000]
            east = ["KTLH", 30397490, -84328890, 80000]
            if lon > -85.2:
                east[3] = 40000 if lon < -85 else 10000
            return route.fulfill(json=west[:3] + [[west, east]])
        if url.path.startswith("/volume/"):
            if mode == "bad-volume":
                return route.abort()
            return route.fulfill(body=tile, content_type="image/png")
        return route.fulfill(path=assets / url.path.removeprefix("/assets/"))
    if url.hostname == "api.rainviewer.com" and mode != "offline":
        past = [] if mode == "empty" else [
            {"time": i * 600, "path": f"/v2/radar/{i}"} for i in range(1, 5)
        ]
        return route.fulfill(json={"radar": {"past": past}}, headers={"Access-Control-Allow-Origin": "*"})
    if url.hostname == "unidata-nexrad-level2.s3.amazonaws.com":
        now = datetime.now(timezone.utc)
        site = parse_qs(url.query)["prefix"][0].split("/")[3]
        if mode == "bad-volume":
            # Use unseen keys so a valid image cache hit cannot bypass this failure.
            now -= timedelta(minutes=11)
        if mode == "stale" and site == "KEVX":
            now -= timedelta(minutes=40)
        keys = "".join((now - timedelta(minutes=i)).strftime(
            f"<Key>%Y/%m/%d/{site}/{site}%Y%m%d_%H%M%S_V06</Key>") for i in (130, 45, 5))
        return route.fulfill(body="<ListBucketResult>" + keys + "</ListBucketResult>",
                             content_type="application/xml", headers={"Access-Control-Allow-Origin": "*"})
    if url.hostname == "api.weather.gov":
        zone = "https://api.weather.gov/zones/forecast/WAZ001"
        if route.request.url == zone:
            data = {"geometry": {"type": "Polygon", "coordinates": [
                [[-122.4, 47.5], [-122.2, 47.6], [-122.4, 47.7], [-122.4, 47.5]]
            ]}}
        else:
            data = {"features": [{"geometry": None, "properties": {"event": "Test", "affectedZones": [zone]}}]}
        return route.fulfill(json=data, headers={"Access-Control-Allow-Origin": "*"})
    if mode == "offline" or (mode in ("fallback", "failed") and url.hostname == "tilecache.rainviewer.com"):
        return route.abort()
    return route.fulfill(body=tile, content_type="image/png")


with sync_playwright() as playwright:
    browser = playwright.chromium.launch(executable_path=which("google-chrome"), chromium_sandbox=True)
    page = browser.new_page(viewport={"width": 390, "height": 700})
    page.set_default_timeout(5000)
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.route("**/*", respond)
    page.add_init_script("window.FairweatherBridge={onMapEvent:(e,v)=>window.last=JSON.parse(v)}")
    page.goto(origin + "/assets/radar_map.html?lat=47.6062&lon=-122.3321&cc=US")
    page.wait_for_function("last.label === 'Radar unavailable'")
    assert counts["mesonet.agron.iastate.edu"] > 0
    for mode in ("empty", "fallback"):
        page.evaluate("fwRefreshRadar()")
        page.wait_for_function("last.label === 'NEXRAD · Live'")
    mode = "failed"
    page.evaluate("fwSetLocation(49.28,-123.12,'Vancouver','CA')")
    page.wait_for_function("last.label === 'Radar unavailable'")
    mode = "online"
    page.evaluate("fwSetLocation(47.6062,-122.3321,'Seattle','US')")
    page.wait_for_function("last.label.startsWith('RainViewer')")
    for index in (0, 1, 2, 3):
        page.evaluate("fwStepFrame(1)")
        page.wait_for_function("i => last.index === i && last.label.startsWith('RainViewer')", arg=index)
        assert page.locator(".leaflet-fwWeather-pane .leaflet-layer").count() == 1
    page.evaluate("fwTogglePlay()")
    page.wait_for_function("last.playing && last.index === 0 && last.label.startsWith('RainViewer')")
    page.evaluate("fwSetOverlay('radar', false)")
    assert not page.evaluate("last.playing")
    assert page.evaluate("last.label") == "Radar off"
    page.evaluate("fwSetOverlay('gibsSnow',true)")
    page.wait_for_selector('img[src*="/default/default/GoogleMapsCompatible_Level8/"]')
    page.evaluate("fwSetOverlay('alerts',true)")
    page.wait_for_selector(".leaflet-overlay-pane path")
    page.evaluate("loadAlertsOverlay()")
    assert counts["api.weather.gov"] == 2
    page.evaluate("fwSetLocation(30.25,-85.65,'Lynn Haven','US')")
    page.click("[data-mode=radar]")
    page.wait_for_function("last.label.startsWith('RainViewer')")
    def move(lon, zoom):
        page.evaluate("([lon,z])=>map.setView([30.25,lon],z,{animate:false})", [lon, zoom])
        page.wait_for_timeout(350)

    move(-85.65, 9)
    page.wait_for_function("last.label.startsWith('Auto HD · KEVX · REF')")
    move(-85.1, 8)
    assert page.evaluate("last.label.startsWith('Auto HD · KEVX')")
    move(-84.35, 10)
    page.wait_for_function("last.label.startsWith('Auto HD · KTLH')")
    move(-74, 10)
    page.wait_for_function("last.label.startsWith('RainViewer')")
    mode = "stale"
    move(-85.65, 9)
    page.wait_for_function("last.label.startsWith('Auto HD · KTLH')")
    mode = "bad-volume"
    page.evaluate("fwRefreshRadar()")
    page.wait_for_function("last.label.startsWith('RainViewer')")
    mode = "online"
    page.evaluate("fwRefreshRadar()")
    page.wait_for_function("last.label.startsWith('Auto HD · KEVX')")
    move(-85.65, 7)
    page.wait_for_function("last.label.startsWith('RainViewer')")
    page.click("[data-mode=local]")
    page.wait_for_function("last.label.startsWith('KEVX · REF')")
    assert page.locator("#seek").get_attribute("max") == "1"
    page.click("#prev")
    page.wait_for_function("last.index === 0 && last.label.startsWith('KEVX')")
    page.click("#layers")
    page.check("[data-overlay=gibsImerg]")
    assert not page.is_checked("[data-overlay=radar]")
    page.click("#done")
    page.click("[data-mode=future]")
    page.wait_for_function("last.label.startsWith('Forecast')")
    assert not page.is_checked("[data-overlay=gibsImerg]")
    assert counts["geo.weather.gc.ca"] > 0
    move(-85.65, 10)
    page.wait_for_function("last.label.startsWith('Forecast')")
    move(-85.65, 7)
    page.locator("#seek").evaluate("s=>{s.value=5;s.dispatchEvent(new Event('input'))}")
    page.wait_for_function("last.index === 5 && last.label.startsWith('Forecast')")
    page.set_viewport_size({"width": 700, "height": 320})
    page.click("[data-mode=local]")
    page.click("[data-mode=radar]")
    page.wait_for_function("last.label.startsWith('RainViewer')")
    assert not errors, errors
    browser.close()
print("Radar smoke tests passed")
