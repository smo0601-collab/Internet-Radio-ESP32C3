#!/usr/bin/env python3
"""Testet web/ im Browser gegen ein nachgebautes Radio (pip install playwright).
Aufruf: tests/web_test.py [Ordner für Bildschirmfotos]"""
import gzip, http.server, json, os, re, sys, threading, urllib.parse as U
from playwright.sync_api import sync_playwright
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
h = open(R + '/RetroRadio/webui.h', encoding='utf-8').read()
def gz(n): return bytes(int(x) for x in re.search(n + r'\[\d+\] PROGMEM = \{(.*?)\};', h, re.S).group(1).replace('\n', '').split(',') if x.strip())
FW = {9: b'\xe9' + bytes(11) + b'\x09' + bytes(5000), 5: b'\xe9' + bytes(11) + b'\x05' + bytes(4000)}
class Radio:
    def __init__(s, chip):
        s.chip, s.st, s.cmds, s.upload, s.backup = chip, 'Radio Eins\thttp://a.example/1.mp3\nDLF\thttp://b.example/2.mp3\n', [], None, None
        s.al = dict(on=0, t='06:30', d=31, v=8, u='http://b.example/2.mp3')
def serve(r):
    class H(http.server.BaseHTTPRequestHandler):
        def log_message(s, *a): pass
        def out(s, c, t, b, *hd):
            b = b if isinstance(b, bytes) else b.encode(); s.send_response(c); s.send_header('Content-Type', t); s.send_header('Content-Length', str(len(b)))
            for k, v in hd: s.send_header(k, v)
            s.end_headers(); s.wfile.write(b)
        def do_GET(s):
            p = s.path.split('?')[0]
            if p == '/': s.out(200, 'text/html; charset=utf-8', gz('MAIN_GZ'), ('Content-Encoding', 'gzip'))
            elif p == '/setup': s.out(200, 'text/html; charset=utf-8', gz('SETUP_GZ'), ('Content-Encoding', 'gzip'))
            elif p == '/s.css': s.out(200, 'text/css', gz('STYLE_GZ'), ('Content-Encoding', 'gzip'))
            elif p == '/need': s.out(200, 'text/plain', '1')
            elif p == '/scan': s.out(200, 'application/json', '[{"s":"Netz","r":-50,"e":1}]')
            elif p == '/api/stations': s.out(200, 'text/plain; charset=utf-8', r.st)
            elif p == '/api/status': s.out(200, 'application/json', json.dumps(dict(idx=0, name='Radio Eins', title='Titel <b>', state=2, play=True, standby=False, vol=9, disp=12, ring=0, sbc=1, al=r.al, eq=[0, 0, 0], sch=0, son='07:00', soff='22:00', time='07:30', sleep=0, ssid='x', rssi=-50, ip='1.2.3.4', heap=100000, chip=r.chip, fmt='Formate', buf=50, bufkb=600, ver='3.0.0')))
            else: s.out(200, 'text/plain', 'x')
        def do_POST(s):
            b = s.rfile.read(int(s.headers.get('Content-Length', 0))); q = dict(U.parse_qsl(s.path.partition('?')[2]))
            if s.path.startswith('/api/cmd'):
                q.update(U.parse_qsl(b.decode())); r.cmds.append(q)
            elif s.path == '/api/stations': r.st = b.decode()
            elif s.path == '/update': r.upload = b
            elif s.path == '/api/backup': r.backup = b.decode()
            s.out(200, 'text/plain; charset=utf-8', 'OK')
    srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv.server_port
HITS = [dict(name='Jazz <Eins>', url_resolved='http://j.example/a', codec='MP3', bitrate=128, hls=0), dict(name='Jazz AAC', url_resolved='https://j.example/b', codec='AAC+', bitrate=64, hls=0),
        dict(name='Jazz Ogg', url_resolved='http://j.example/c', codec='OGG', bitrate=96, hls=0), dict(name='Doppelt', url_resolved='http://j.example/a', codec='MP3', bitrate=128, hls=0)]
cors = {'Access-Control-Allow-Origin': '*'}
with sync_playwright() as p:
    b = p.chromium.launch()
    for chip, cid, n in (('ESP32-S3', 9, 2), ('ESP32-C3', 5, 1)):
        r = Radio(chip); port = serve(r); errs = []
        pg = b.new_page(viewport=dict(width=390, height=800)); pg.on('pageerror', lambda e: errs.append(str(e))); pg.on('dialog', lambda d: d.accept())
        pg.route('https://de1.api.radio-browser.info/**', lambda x: x.abort())                       # erster Server tot -> nächster
        pg.route('https://de2.api.radio-browser.info/**', lambda x: x.fulfill(json=HITS, headers=cors))
        files = dict(C3=dict(name='RetroRadio_3.1.0_update.bin', size=len(FW[5])), S3=dict(name='RetroRadio_3.1.0_S3_update.bin', size=len(FW[9])))
        pg.route('https://raw.githubusercontent.com/**', lambda x: x.fulfill(json=dict(ver='3.1.0', info='Neu.', files=files), headers=cors) if 'version.json' in x.request.url
                 else x.fulfill(body=FW[9 if '_S3_' in x.request.url else 5], headers=cors))
        pg.goto(f'http://127.0.0.1:{port}/'); pg.wait_for_selector('#list li')
        # Suche
        pg.click('[data-t=edit]'); pg.fill('#q', 'jazz'); pg.press('#q', 'Enter'); pg.wait_for_selector('#res li')
        assert pg.locator('#res li').count() == n, pg.inner_text('#res')
        assert 'Jazz <Eins>' in pg.inner_text('#res')
        pg.locator('#res li button').first.click(); pg.wait_for_timeout(200); assert r.cmds[-1] == dict(c='url', u='http://j.example/a', n='Jazz <Eins>'), r.cmds[-1]
        pg.locator('#res li button:has-text("+ Liste")').first.click(); pg.wait_for_timeout(300); assert 'Jazz <Eins>\thttp://j.example/a' in r.st
        if len(sys.argv) > 1: pg.screenshot(path=f'{sys.argv[1]}/suche_{cid}.png', full_page=True)
        # Wecker
        pg.click('[data-t=set]'); pg.check('#aon'); pg.fill('#at', '05:45'); pg.locator('#ad label').nth(5).click(); pg.locator('#ad label').nth(0).click(); pg.click('#t-set button:has-text("Speichern") >> nth=0'); pg.wait_for_timeout(200)
        assert r.cmds[-1] == dict(c='alarm', on='1', t='05:45', v='8', d='62', u='http://b.example/2.mp3'), r.cmds[-1]
        if len(sys.argv) > 1: pg.screenshot(path=f'{sys.argv[1]}/wecker_{cid}.png', full_page=True)
        # Anzeige Automatisch
        pg.click('[data-t=disp]'); assert pg.locator('#dsp input').count() == 13 and pg.locator('#dsp input').nth(12).is_checked()
        # Update: falscher Chip, dann online
        pg.click('[data-t=sys]'); pg.click('summary:has-text("Datei von Hand")')
        pg.set_input_files('#fw', files=[dict(name='x.bin', mimeType='application/octet-stream', buffer=FW[14 - cid])]); pg.click('#t-sys button:text-is("Hochladen")'); pg.wait_for_timeout(200)
        assert 'anderen Chip' in pg.inner_text('#um') and r.upload is None
        pg.click('text=Nach Update suchen'); pg.wait_for_selector('#ub:visible'); assert '3.1.0' in pg.inner_text('#um')
        if len(sys.argv) > 1: pg.screenshot(path=f'{sys.argv[1]}/system_{cid}.png', full_page=True)
        pg.click('#ub'); pg.wait_for_timeout(600); assert r.upload and FW[cid] in r.upload, pg.inner_text('#um')
        # Sicherung
        pg.set_input_files('#bf', files=[dict(name='s.txt', mimeType='text/plain', buffer=b'RetroRadio-Sicherung 1\n')]); pg.wait_for_timeout(300); assert r.backup.startswith('RetroRadio-Sicherung')
        # Einrichtung
        pg.goto(f'http://127.0.0.1:{port}/setup'); pg.wait_for_timeout(300); assert 'festlegen' in pg.inner_text('#ah')
        assert not errs, errs
        print(chip, 'Web-Tests: ok')
    b.close()
