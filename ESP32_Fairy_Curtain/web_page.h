/**
 * @file    web_page.h
 * @brief   The settings web page (HTML + CSS + JS in one string).
 *          Taken over from LED_Matrix_Panel, adapted for the 20x20 curtain.
 *
 * Written in Czech; English comes from the EN table in the script: every
 * text node (and placeholder) whose text is a key there is replaced when the
 * language is English. Texts built in JS use L('czech','english').
 *
 * Stored in flash and sent as is. The page talks to the panel only through
 * the JSON API in web.cpp, so it can be edited without touching C++.
 * Field names: every input has data-k="<key>" matching Settings::toJson().
 */
#pragma once

#include <pgmspace.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="cs"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 Fairy Curtain</title>
<link rel="icon" href="data:,">
<style>
:root{--bg:#f4f5f7;--card:#fff;--tx:#1c1e21;--mut:#6b7280;--ln:#e3e5e8;--ac:#0a84ff;--ok:#1a9b4b;--bad:#d93025}
@media(prefers-color-scheme:dark){:root{--bg:#121316;--card:#1c1e22;--tx:#e8e9eb;--mut:#9aa0a6;--ln:#2c2f34;--ac:#4aa3ff}}
*{box-sizing:border-box}body{margin:0;font:15px/1.5 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--tx)}
header{padding:14px 16px 0;max-width:760px;margin:auto}h1{font-size:20px;margin:0 0 2px;font-weight:600}
#sub{color:var(--mut);font-size:13px}
nav{display:flex;flex-wrap:wrap;gap:4px;padding:12px 16px;max-width:760px;margin:auto}
nav button{flex:1 1 auto;border:1px solid var(--ln);background:var(--card);color:var(--tx);padding:6px 8px;border-radius:999px;font:inherit;font-size:14px;cursor:pointer;white-space:nowrap;text-align:center}
nav button.on{background:var(--ac);border-color:var(--ac);color:#fff}
main{max-width:760px;margin:auto;padding:0 16px 40px}
section{display:none}section.on{display:block}
.card{background:var(--card);border:1px solid var(--ln);border-radius:12px;padding:14px 16px;margin-bottom:12px}
.card h2{font-size:15px;margin:0 0 10px;font-weight:600}
.row{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:7px 0;border-top:1px solid var(--ln)}
.row:first-of-type{border-top:0}.row label{flex:1}.row small{display:block;color:var(--mut);font-size:12px}
input[type=number],input[type=text],input[type=password],input[type=time],select{width:150px;padding:6px 8px;border:1px solid var(--ln);border-radius:8px;background:var(--bg);color:var(--tx);font:inherit}
#mq input[type=text],#mq input[type=password]{width:210px}input[type=range]{width:150px}input[type=color]{width:56px;height:32px;border:1px solid var(--ln);border-radius:8px;background:none;padding:2px}
input[type=checkbox]{width:20px;height:20px;accent-color:var(--ac)}
.btn{border:0;background:var(--ac);color:#fff;padding:9px 16px;border-radius:9px;font:inherit;cursor:pointer}
.btn.sec{background:var(--ln);color:var(--tx)}.btn.bad{background:var(--bad)}
.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}[hidden]{display:none!important}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 14px}.kv b{font-weight:500;color:var(--mut)}
.list div{padding:8px 0;border-top:1px solid var(--ln);cursor:pointer}.list div:first-child{border-top:0}
#seen div,#grp div{display:flex;align-items:center;gap:10px;cursor:default}#seen div>span:first-child,#grp div>span:first-child{flex:1}#seen .btn,#grp .btn{padding:6px 12px}
.tag{font-size:12px;padding:3px 9px;border-radius:99px;background:var(--ac);color:#fff}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#222;color:#fff;padding:9px 16px;border-radius:9px;opacity:0;transition:.3s;pointer-events:none}
#toast.on{opacity:1}.mut{color:var(--mut);font-size:13px}
.seg{display:flex;gap:6px;flex-wrap:wrap}.seg button{border:1px solid var(--ln);background:var(--bg);color:var(--tx);padding:6px 12px;border-radius:8px;cursor:pointer;font:inherit}
.seg button.on{background:var(--ac);color:#fff;border-color:var(--ac)}
.seg button:disabled,input:disabled,select:disabled{opacity:.4;cursor:not-allowed}.warn{color:#f59e0b;font-size:13px}
progress{width:100%}
.mgrid{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:10px}
.mt{border:1px solid var(--ln);border-radius:10px;padding:6px;text-align:center;font-size:12px}.mt.on{border-color:var(--ac);box-shadow:0 0 0 1px var(--ac)}
.mt canvas{width:100%;aspect-ratio:1;background:#0b0c0e;border-radius:6px;display:block;margin-bottom:4px}
.mt .mb{display:flex;gap:4px;justify-content:center;flex-wrap:wrap;margin-top:4px}
.mt select{width:100%;font-size:11px;padding:3px 4px;margin-top:4px;border:1px solid var(--ln);background:var(--bg);color:var(--tx);border-radius:6px}
.ms{display:flex;gap:5px;align-items:center;justify-content:center;cursor:pointer}.ms input{width:16px;height:16px;flex:none}
.mt button{font:inherit;font-size:11px;padding:3px 7px;border:1px solid var(--ln);background:var(--bg);color:var(--tx);border-radius:6px;cursor:pointer}
#ecv{display:block;width:100%;max-width:400px;aspect-ratio:1;margin:0 auto;background:#0b0c0e;border-radius:10px;touch-action:none;cursor:crosshair}
.pal{display:flex;gap:7px;flex-wrap:wrap;align-items:center;margin:10px 0}
.pal b{width:30px;height:30px;border-radius:50%;border:2px solid var(--ln);cursor:pointer;display:inline-block;box-sizing:border-box}
.pal b.on{border-color:var(--tx);box-shadow:0 0 0 2px var(--ac)}
#pv{display:block;margin:4px auto 0;width:220px;height:220px;background:#0b0c0e;border-radius:10px}
footer{max-width:760px;margin:0 auto;padding:8px 16px 28px;text-align:center;color:var(--mut);font-size:13px}footer a{color:var(--ac);text-decoration:none;font-weight:600}
</style></head><body>
<header><h1>ESP32 Fairy Curtain</h1><div id="sub">načítám…</div></header>
<nav id="nav"></nav>
<main>

<section id="s-stav">
 <div class="card"><h2>Na závěsu</h2><canvas id="pv" width="220" height="220"></canvas><p class="mut" id="pvt" style="text-align:center"></p>
  <div class="btns" style="justify-content:center"><button class="btn bad" id="pwr" onclick="power()">Vypnout závěs</button><span id="mus"><button class="btn sec" data-mm="1" onclick="music(1)">Hudba 1</button> <button class="btn sec" data-mm="2" onclick="music(2)">Hudba 2</button> <button class="btn sec" data-mm="3" onclick="music(3)">Hudba 3</button> <button class="btn sec" data-mm="4" onclick="music(4)">Hudba 4</button></span></div></div>
 <div class="card"><h2>Právě teď</h2><div class="kv" id="st"></div></div>
 <div class="card"><h2>Obrazovka</h2>
  <div class="seg" id="modes"><button data-m="AUTO">Automaticky</button><button data-m="ROTATE">Střídání</button><button data-m="CLOCK">Hodiny</button><button data-m="PLANE">Letadlo</button><button data-m="RADAR">Radar</button><button data-m="FORECAST">Předpověď</button><button data-m="MOTIF">Motiv</button></div>
  <p class="mut">Automaticky: hodiny a občas předpověď, při dešti v okruhu radar, letadlo podle nastavení. Střídání: vybrané obrazovky dokola. Volba se pamatuje i po restartu. Nastavení je v záložce Displej.</p></div>
</section>

<section id="s-zaves">
 <div class="card"><h2>Bluetooth spojení</h2><div class="kv" id="cst"></div>
  <div class="btns"><button class="btn" onclick="post('/api/curtain/test')">Testovací obrázek</button><button class="btn sec" onclick="post('/api/curtain/reconnect')">Znovu připojit</button>
  <button class="btn bad" onclick="if(confirm(L('Zapomenout tento závěs? Připojí se první nalezený.','Forget this curtain? The first one found will be used.')))post('/api/curtain/forget')">Zapomenout závěs</button></div></div>
 <div class="card"><h2>Nalezené závěsy</h2>
  <p class="mut">Je-li v dosahu více závěsů, vyber ten, který se má ovládat. Volba se zapamatuje.</p>
  <div class="list" id="seen"></div><p class="mut" id="seenAge"></p>
  <div class="btns"><button class="btn sec" id="scanBtn" onclick="curtainScan()">Hledat závěsy</button></div></div>
 <div class="card"><h2>Paralelní ovládání</h2>
  <p class="mut">Závěsy ve skupině ukazují stejný obrázek. ESP32 se připojí k prvnímu, pošle obrázek, odpojí se a pokračuje dalším, dokola. Přidejte je tlačítkem + Skupina v seznamu nalezených závěsů (nejvýš 6).</p>
  <div class="list" id="grp"></div></div>
 <div class="card"><h2>Závěs</h2>
  <div class="row"><label>Ovládat závěs<small>vypnuto = Bluetooth se uvolní pro aplikaci Hello Fairy</small></label><input type="checkbox" data-k="fairyOn"></div>
  <div class="row"><label>Adresa závěsu<small>prázdné = první nalezený „Hello Fairy“, pak se zapamatuje</small></label><input type="text" maxlength="17" placeholder="be:29:75:01:12:4d" data-k="fairyMac"></div>
  <div class="row"><label>Znovu poslat obrázek<small>minuty, 0 = nikdy; vrátí obrázek po přepnutí ovladačem</small></label><input type="number" min="0" max="1440" data-k="fairyRefresh"></div>
  <div class="row"><label>Překreslování<small>nejrychlejší posílá jen změny; když se objeví chybné body, zvolte pomalejší</small></label><select data-k="fairySpeed" data-type="int"><option value="2">nejrychlejší</option><option value="1">rychlé</option><option value="0">pomalé, jistota</option></select></div>
 </div>
 <div class="card"><h2>Montáž</h2>
  <p class="mut">Když je obrázek otočený nebo zrcadlený, pusť testovací obrázek (bílý řádek nahoře i dole, barvy zleva červená → fialová) a oprav to tady.</p>
  <div class="row"><label>Otočení<small>ve směru hodinových ručiček</small></label><select data-k="fairyRot" data-type="int"><option value="0">0°</option><option value="90">90°</option><option value="180">180°</option><option value="270">270°</option></select></div>
  <div class="row"><label>Zrcadlit vodorovně</label><input type="checkbox" data-k="fairyFlipH"></div>
  <div class="row"><label>Zrcadlit svisle</label><input type="checkbox" data-k="fairyFlipV"></div>
 </div>
</section>

<section id="s-motivy">
 <div class="card"><h2>Přehrávání</h2>
  <p class="mut">U každého motivu zaškrtněte, jestli se má promítat. Vybrané motivy se střídají dokola v režimu Motiv (záložka Stav) a při střídání obrazovek (záložka Displej).</p>
  <div class="row"><label>Střídat vybrané motivy<small>jinak svítí jen jeden, zvolený tlačítkem Zobrazit</small></label><input type="checkbox" data-k="motifCycle"></div>
  <div class="row"><label>Jeden motiv<small>sekundy, aspoň 10</small></label><input type="number" min="10" max="3600" data-k="motifCycleS"></div>
  <div class="btns"><button class="btn sec" onclick="motSelAll(true)">Vybrat vše</button><button class="btn sec" onclick="motSelAll(false)">Zrušit výběr</button></div>
  <p class="mut">Pod každým motivem jde vybrat pohyb a rychlost. Posun a blikání dělá závěs sám. Třpyt, sněžení a postupné kreslení posílá ESP32 krok za krokem, nejplynulejší jsou s překreslováním „nejrychlejší“ (záložka Závěs). Náhled je jen orientační.</p>
  <p class="mut" id="mselcnt"></p>
 </div>
 <div class="card"><h2>Vánoční knihovna</h2><div class="mgrid" id="mlib"></div>
  <div class="btns" id="mrest" hidden><button class="btn sec" onclick="motifsRestore()">Obnovit smazané motivy</button><span class="mut" id="mhid" style="align-self:center"></span></div></div>
 <div class="card"><h2>Moje motivy <span class="mut" id="mcnt"></span></h2><div class="mgrid" id="muser"></div><p class="mut" id="mnone">Zatím žádné. Nakreslete si vlastní v editoru níže.</p></div>
 <div class="card"><h2>Editor</h2>
  <div class="row"><label>Název</label><input type="text" id="ename" maxlength="23" placeholder="Můj motiv"></div>
  <p class="mut" id="einfo"></p>
  <canvas id="ecv" width="400" height="400"></canvas>
  <div class="pal" id="epal"></div>
  <div class="row"><label>Vlastní barva<small>odstín, závěs neumí jas jednotlivých bodů</small></label><input type="range" id="ehue" min="0" max="180" value="45"></div>
  <div class="seg" id="etools"><button data-t="pen" class="on">Kreslit</button><button data-t="fill">Vyplnit plochu</button><button data-t="pick">Kapátko</button></div>
  <div class="row"><label>Živě na závěsu<small>každá změna se pošle na závěs (s malým zpožděním)</small></label><input type="checkbox" id="elive"></div>
  <div class="btns"><button class="btn" onclick="edSave(false)">Uložit</button><button class="btn sec" onclick="edSave(true)">Uložit jako nový</button>
   <button class="btn sec" onclick="edPreview()">Ukázat na závěsu</button><button class="btn sec" onclick="edNew()">Nový</button><button class="btn sec" onclick="edClear()">Vymazat</button></div>
 </div>
</section>

<section id="s-wifi">
 <div class="card"><h2>Připojení</h2><div class="kv" id="wst"></div></div>
 <div class="card"><h2>Připojit k síti</h2>
  <div class="row"><label>Název sítě (SSID)</label><input type="text" id="wssid" autocomplete="off"></div>
  <div class="row"><label>Heslo</label><input type="password" id="wpass"></div>
  <div class="btns"><button class="btn" onclick="wifiConnect()">Připojit</button><button class="btn sec" onclick="scan()">Nalezené sítě</button></div>
  <div class="list" id="nets"></div></div>
 <div class="card"><h2>Zapomenout síť</h2><p class="mut">Zařízení zapomene domácí WiFi a znovu vytvoří vlastní síť pro nastavení.</p>
  <button class="btn bad" onclick="if(confirm(L('Opravdu zapomenout WiFi?','Really forget the WiFi?')))post('/api/wifi/forget')">Zapomenout</button></div>
</section>

<section id="s-poloha">
 <div class="card"><h2>Kde závěs je</h2>
  <div class="row"><label>Hledat obec<small>potřebuje internet v telefonu / počítači</small></label><input type="text" id="q" placeholder="např. Brno"></div>
  <div class="list" id="geo"></div>
  <div class="row"><label>Název místa</label><input type="text" data-k="place"></div>
  <div class="row"><label>Zeměpisná šířka</label><input type="number" step="0.0001" data-k="lat"></div>
  <div class="row"><label>Zeměpisná délka</label><input type="number" step="0.0001" data-k="lon"></div>
  <p class="mut">Poloha určuje okruh pro letadla i déšť a bílou LED uprostřed radaru.</p></div>
</section>

<section id="s-letadla">
 <div class="card"><h2>Letadla (adsb.fi)</h2>
  <div class="row"><label>Zobrazovat letadla</label><input type="checkbox" data-k="planeOn"></div>
  <div class="row"><label>Okruh<small>km od polohy, 1–100</small></label><input type="number" min="1" max="100" data-k="planeRadius" oninput="viewDraw()"></div>
  <div class="row"><label>Minimální výška<small>m, ignoruje např. letiště</small></label><input type="number" min="0" max="15000" step="50" data-k="planeMinAlt"></div>
  <div class="row"><label>Jen letadla s volacím znakem</label><input type="checkbox" data-k="planeCallsign"></div>
  <div class="row"><label>Interval dotazů<small>s, 5–300</small></label><input type="number" min="5" max="300" data-k="planePeriod"></div>
  <div class="row"><label>Zobrazit aspoň<small>s, i když letadlo odletí</small></label><input type="number" min="0" max="120" data-k="planeMinShow"></div>
  <div class="row"><label>Barva podle výšky<small>červená pod 1 km, oranžová, žlutá, zelená, tyrkysová nad 9 km</small></label><input type="checkbox" data-k="planeColAlt"></div>
  <div class="row"><label>Jinak barva letadla</label><select class="col" data-k="planeCol" data-type="int"></select></div>
 </div>
 <div class="card"><h2>Směr výhledu</h2>
  <p class="mut">Letadlo ve směru, kam se díváš (např. z okna), se ukáže i za okruhem a má přednost před ostatními.</p>
  <div class="row"><label>Používat směr výhledu</label><input type="checkbox" data-k="viewOn" onchange="viewDraw()"></div>
  <div class="row"><label>Směr</label><select data-k="viewDir" data-type="int" onchange="viewDraw()"><option value="0">S – sever</option><option value="45">SV – severovýchod</option><option value="90">V – východ</option><option value="135">JV – jihovýchod</option><option value="180">J – jih</option><option value="225">JZ – jihozápad</option><option value="270">Z – západ</option><option value="315">SZ – severozápad</option></select></div>
  <div class="row"><label>Šířka výhledu<small>± stupňů od směru, 5–90</small></label><input type="number" min="5" max="90" data-k="viewHalf" oninput="viewDraw()"></div>
  <div class="row"><label>Dosah ve výhledu<small>km, 1–50, nezávisle na okruhu</small></label><input type="number" min="1" max="50" data-k="viewRange" oninput="viewDraw()"></div>
  <svg id="viewSvg" viewBox="-110 -110 220 220" style="width:220px;height:220px;display:block;margin:10px auto 0"></svg>
 </div>
</section>

<section id="s-radar">
 <div class="card"><h2>Srážkový radar</h2>
  <p class="warn" id="radarNo" hidden>Tato deska nemá přídavnou paměť (PSRAM), na radar jí nestačí paměť. Radar funguje s deskou ESP32-S3 s PSRAM, například N16R8.</p>
  <div class="row"><label>Zobrazovat radar</label><input type="checkbox" data-k="radarOn"></div>
  <div class="row"><label>Zdroj dat</label><select data-k="radarSrc" data-type="int"><option value="0">ČHMÚ</option><option value="2">RainViewer</option></select></div>
  <div class="row"><label>Okruh srážek<small>km od polohy, 5–500</small></label><input type="number" min="5" max="500" data-k="rainRadius"></div>
  <div class="row"><label>Práh intenzity<small>dBZ – 20 slabý déšť, 40 silný, 52+ bouřka</small></label><input type="number" min="4" max="60" step="4" data-k="rainDbz"></div>
  <div class="row"><label>Hranice republiky<small>růžově, kde neprší</small></label><input type="checkbox" data-k="radarBorder"></div>
  <p class="mut">Závěs ukazuje výřez 20 × 20 bodů kolem polohy (asi 120 × 120 km), bílý bod je poloha. Jen nejnovější snímek – animace by byla na závěs příliš pomalá.</p>
 </div>
</section>

<section id="s-hodiny">
 <div class="card"><h2>Hodiny</h2>
  <div class="row"><label>Barva času</label><select class="col" data-k="clockCol" data-type="int"></select></div>
  <div class="row"><label>Datum<small>pod časem, malým písmem</small></label><input type="checkbox" data-k="clockDate"></div>
  <div class="row"><label>Formát data<small>den a měsíc, rok se na šířku 20 bodů nevejde</small></label><select data-k="dateFmt" data-type="int"><option value="0">D.M (8.12)</option><option value="1">D.M. (8.12.)</option><option value="2">DD.MM (08.12)</option><option value="3">DD:MM (08:12)</option><option value="4">DD/MM (08/12)</option><option value="5">MM/DD (12/08)</option><option value="6">DD-MM (08-12)</option></select></div>
  <div class="row"><label>Barva data</label><select class="col" data-k="dateCol" data-type="int"></select></div>
  <p class="mut">Závěs neumí jas jednotlivých bodů, jen barvu – proto žádné vteřiny ani stíny.</p>
 </div>
 <div class="card" id="fcCard"><h2>Předpověď počasí</h2>
  <div class="row"><label>Zobrazovat počasí<small>ikona a teplota teď, data Open-Meteo</small></label><input type="checkbox" data-k="fcOn"></div>
  <div class="row"><label>Hodiny mezi předpověďmi<small>sekundy</small></label><input type="number" min="5" max="3600" data-k="fcEvery"></div>
  <div class="row"><label>Předpověď zobrazit na<small>sekundy</small></label><input type="number" min="5" max="600" data-k="fcShow"></div>
 </div>
</section>

<section id="s-displej">
 <div class="card" id="autoCard"><h2>Automatický režim</h2>
  <div class="row"><label>Letadla<small>když je letadlo v okruhu nebo ve výhledu</small></label><select data-k="autoPlane" data-type="int"><option value="0">ukázat ihned</option><option value="1">ukazovat občas</option><option value="2">nikdy</option></select></div>
  <div class="row"><label>Občas: zobrazit na<small>sekundy</small></label><input type="number" min="10" max="600" data-k="autoPlaneShow"></div>
  <div class="row"><label>Občas: pauza mezi<small>sekundy</small></label><input type="number" min="10" max="3600" data-k="autoPlaneEvery"></div>
  <p class="mut">Jinak hodiny a předpověď (nastavení v záložce Hodiny a počasí), při dešti v okruhu radar.</p>
 </div>
 <div class="card"><h2>Střídání obrazovek</h2>
  <div class="row"><label>Hodiny</label><input type="checkbox" data-k="rotClock"></div>
  <div class="row"><label>Předpověď</label><input type="checkbox" data-k="rotForecast"></div>
  <div class="row"><label>Radar</label><input type="checkbox" data-k="rotRadar"></div>
  <div class="row"><label>Radar i bez deště<small>jinak se bez srážek v okruhu přeskočí</small></label><input type="checkbox" data-k="rotRadarDry"></div>
  <div class="row"><label>Letadlo<small>přeskočí se, když žádné neletí</small></label><input type="checkbox" data-k="rotPlane"></div>
  <div class="row"><label>Motiv<small>motivy vybrané v záložce Motivy</small></label><input type="checkbox" data-k="rotMotif"></div>
  <div class="row"><label>Interval<small>sekundy na obrazovku, aspoň 10</small></label><input type="number" min="10" max="3600" data-k="rotS"></div>
 </div>
 <div class="card"><h2>Jas</h2>
  <div class="row"><label>Ve dne <small id="bdv"></small></label><input type="range" min="1" max="100" data-k="brightDay" oninput="bdv.textContent=this.value+' %'"></div>
  <div class="row"><label>V noci <small id="bnv"></small></label><input type="range" min="1" max="100" data-k="brightNight" oninput="bnv.textContent=this.value+' %'"></div>
 </div>
 <div class="card"><h2>Noční režim</h2>
  <div class="row"><label>Kdy je noc</label><select data-k="nightMode" data-type="int"><option value="0">nikdy</option><option value="1">podle času</option><option value="2">od západu do východu slunce</option></select></div>
  <div class="row"><label>Od</label><input type="time" data-k="nightStart"></div>
  <div class="row"><label>Do</label><input type="time" data-k="nightEnd"></div>
  <div class="row"><label>V noci</label><select data-k="nightAction" data-type="int"><option value="0">ztlumit</option><option value="1">vypnout závěs</option></select></div>
  <div class="row"><label>V noci jen hodiny<small>bez letadel a radaru</small></label><input type="checkbox" data-k="nightClockOnly"></div>
 </div>
</section>

<section id="s-system">
 <div class="card"><h2>Zařízení</h2>
  <div class="row"><label>Jazyk / Language<small>tato stránka</small></label><select data-k="lang" onchange="setLang(this.value)"><option value="cs">čeština</option><option value="en">English</option></select></div>
  <div class="row"><label>Název v síti<small>adresa <span id="hn"></span>.local, po restartu</small></label><input type="text" maxlength="31" data-k="hostname"></div>
  <div class="row"><label>Časové pásmo</label><select id="tzsel"></select></div>
  <div class="row"><label>Vlastní (POSIX TZ)</label><input type="text" data-k="tz"></div>
  <div class="row"><label>NTP server<small>název nebo IP adresa; prázdné = pool.ntp.org</small></label><input type="text" maxlength="63" data-k="ntp" placeholder="pool.ntp.org" autocapitalize="off" spellcheck="false"></div>
 </div>
 <div class="card"><h2>Hudební režim</h2>
  <div class="row"><label>Zesílení mikrofonu <small id="mgv"></small><small>1–100; víc = závěs reaguje i na tišší zvuk (Hudba 1–4 na záložce Stav)</small></label><input type="range" min="1" max="100" data-k="musicGain" oninput="mgv.textContent=this.value+' %'"></div>
 </div>
 <div class="card" id="mq"><h2>MQTT server</h2>
  <p class="mut">Ovládání a stav závěsu pro domácí automatizaci (Home Assistant, Node-RED…). Bez adresy serveru je MQTT vypnuté.</p>
  <div class="kv" id="mqst"></div>
  <div class="row"><label>Adresa serveru<small>název nebo IP adresa; prázdné = vypnuto</small></label><input type="text" maxlength="63" data-k="mqttHost" placeholder="192.168.1.10" autocapitalize="off" spellcheck="false"></div>
  <div class="row"><label>Port<small>obvykle 1883, bez šifrování (TLS)</small></label><input type="number" min="1" max="65535" data-k="mqttPort"></div>
  <div class="row"><label>Jméno klienta<small>každé zařízení musí mít jiné</small></label><input type="text" maxlength="32" data-k="mqttClient" autocapitalize="off" spellcheck="false"></div>
  <div class="row"><label>Uživatel MQTT<small>prázdné = bez přihlášení</small></label><input type="text" maxlength="48" data-k="mqttUser" autocomplete="off" autocapitalize="off" spellcheck="false"></div>
  <div class="row"><label>Heslo MQTT<small id="mqpw"></small></label><input type="password" maxlength="64" data-k="mqttPass" autocomplete="new-password"></div>
  <div class="row"><label>Topic<small>%topic% v úplném topicu</small></label><input type="text" maxlength="40" data-k="mqttTopic" oninput="mqttDraw()" autocapitalize="off" spellcheck="false"></div>
  <div class="row"><label>Úplný topic (Full topic)<small>%prefix% = cmnd (příkazy), stat a tele (stavy)</small></label><input type="text" maxlength="64" data-k="mqttFull" oninput="mqttDraw()" placeholder="%prefix%/%topic%/" autocapitalize="off" spellcheck="false"></div>
  <div class="row"><label>Home Assistant<small>přidat závěs do Home Assistantu automaticky (MQTT discovery)</small></label><input type="checkbox" data-k="mqttHa"></div>
  <p class="mut" id="mqex"></p>
 </div>
 <div class="card"><h2>Záloha nastavení</h2>
  <div class="btns"><a class="btn sec" href="/api/export" download="esp32-fairy-curtain-nastaveni.json" style="text-decoration:none">Stáhnout zálohu</a>
  <label class="btn sec">Obnovit ze souboru<input type="file" accept=".json" hidden onchange="importCfg(this)"></label></div></div>
 <div class="card"><h2>Aktualizace firmwaru</h2><p class="mut">Soubor .bin z Arduino IDE (Sketch → Export Compiled Binary).</p>
  <input type="file" id="fw" accept=".bin"><progress id="fwp" value="0" max="100" hidden></progress>
  <div class="btns"><button class="btn" onclick="ota()">Nahrát</button></div></div>
 <div class="card"><h2>Restart a obnovení</h2>
  <div class="btns"><button class="btn sec" onclick="post('/api/reboot')">Restartovat</button>
  <button class="btn bad" onclick="if(confirm(L('Smazat všechna nastavení včetně WiFi?','Delete all settings including the WiFi?')))post('/api/reset')">Tovární nastavení</button></div></div>
</section>

<div class="btns" id="savebar" style="display:none"><button class="btn" onclick="save()">Uložit nastavení</button></div>
</main>
<footer><span>Vymyslel a vytvořil</span> <a href="https://chiptron.cz" target="_blank" rel="noopener">chiptron.cz</a></footer>
<div id="toast"></div>

<script>
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
// English texts, keyed by the Czech text of the page
const EN={'Tato deska nemá přídavnou paměť (PSRAM), na radar jí nestačí paměť. Radar funguje s deskou ESP32-S3 s PSRAM, například N16R8.':'This board has no extra memory (PSRAM), it does not have enough memory for the radar. The radar works with an ESP32-S3 board with PSRAM, for example N16R8.','načítám…':'loading…','Právě teď':'Right now','Obrazovka':'Screen','Automaticky':'Automatic','Střídání':'Rotation','Hodiny':'Clock','Letadlo':'Aircraft','Předpověď':'Forecast',
'Automaticky: hodiny a občas předpověď, při dešti v okruhu radar, letadlo podle nastavení. Střídání: vybrané obrazovky dokola. Volba se pamatuje i po restartu. Nastavení je v záložce Displej.':'Automatic: the clock and now and then the forecast, the radar when it rains nearby, aircraft as set. Rotation: the chosen screens in turn. The choice is kept over a restart. Settings are on the Display tab.',
'Připojení':'Connection','Připojit k síti':'Connect to a network','Název sítě (SSID)':'Network name (SSID)','Heslo':'Password','Připojit':'Connect','Nalezené sítě':'Networks found','Zapomenout síť':'Forget the network',
'Zařízení zapomene domácí WiFi a znovu vytvoří vlastní síť pro nastavení.':'The device forgets the home WiFi and opens its own set-up network again.','Zapomenout':'Forget',
'Kde závěs je':'Where the curtain is','Hledat obec':'Search a town','potřebuje internet v telefonu / počítači':'needs internet on this phone / computer','např. Brno':'e.g. Vienna','Název místa':'Place name','Zeměpisná šířka':'Latitude','Zeměpisná délka':'Longitude',
'Poloha určuje okruh pro letadla i déšť a bílou LED uprostřed radaru.':'The position sets the radius for aircraft and rain and the white LED in the middle of the radar.',
'Letadla (adsb.fi)':'Aircraft (adsb.fi)','Zobrazovat letadla':'Show aircraft','Okruh':'Radius','km od polohy, 1–100':'km from the position, 1–100','Minimální výška':'Minimum altitude','m, ignoruje např. letiště':'m, ignores e.g. an airport',
'Jen letadla s volacím znakem':'Only aircraft with a callsign','Interval dotazů':'Poll interval','s, 5–300':'s, 5–300','Zobrazit aspoň':'Show at least','s, i když letadlo odletí':'s, even when the aircraft is gone',
'Směr výhledu':'Viewing direction','Letadlo ve směru, kam se díváš (např. z okna), se ukáže i za okruhem a má přednost před ostatními.':'An aircraft in the direction you look (e.g. from a window) is shown even beyond the radius and has priority over the others.',
'Používat směr výhledu':'Use the viewing direction','Směr':'Direction','S – sever':'N – north','SV – severovýchod':'NE – north-east','V – východ':'E – east','JV – jihovýchod':'SE – south-east','J – jih':'S – south','JZ – jihozápad':'SW – south-west','Z – západ':'W – west','SZ – severozápad':'NW – north-west',
'Šířka výhledu':'View width','± stupňů od směru, 5–90':'± degrees from the direction, 5–90','Dosah ve výhledu':'Range in the view','km, 1–50, nezávisle na okruhu':'km, 1–50, independent of the radius',
'Srážkový radar':'Precipitation radar','Zobrazovat radar':'Show radar','Zdroj dat':'Data source',
'Okruh srážek':'Rain radius','km od polohy, 5–500':'km from the position, 5–500','Práh intenzity':'Intensity threshold','dBZ – 20 slabý déšť, 40 silný, 52+ bouřka':'dBZ – 20 light rain, 40 heavy, 52+ storm',
'Počet snímků':'Frames','1–6, ČHMÚ po 5 min, RainViewer po 10 min':'1–6, ČHMÚ every 5 min, RainViewer every 10 min','Rychlost animace':'Animation speed','ms na snímek':'ms per frame','Podržet poslední snímek':'Hold the newest frame',
'Legenda dBZ':'dBZ legend','Města na mapě':'Cities on the map','Pozadí mapy':'Map background','tmavě zelená plocha republiky':'dark green land of the country',
'Typ':'Type','ručičkové':'analog','digitální':'digital','Vteřiny':'Seconds','Datum':'Date','Ručičky':'Hands','Číslice (digitální)':'Digits (digital)','Ciferník':'Dial','značky hodin, minutové jsou tmavší':'hour marks, minute marks are dimmer',
'Den v týdnu a měsíc':'Weekday and month','u digitálních celý řádek s datem':'digital: the whole date line','Den a rok':'Day and year','Předpověď počasí':'Weather forecast','Zobrazovat předpověď':'Show the forecast',
'Zobrazovat počasí':'Show the weather','ikona a teplota teď, data Open-Meteo':'icon and temperature now, data Open-Meteo','Hodiny mezi předpověďmi':'Clock between forecasts','sekundy':'seconds','Předpověď zobrazit na':'Show the forecast for',
'Automatický režim':'Automatic mode','Letadla':'Aircraft','když je letadlo v okruhu nebo ve výhledu':'when an aircraft is within the radius or in the view','ukázat ihned':'show at once','ukazovat občas':'now and then','nikdy':'never',
'Občas: zobrazit na':'Now and then: show for','Občas: pauza mezi':'Now and then: pause','Jinak hodiny a předpověď (nastavení v záložce Hodiny a počasí), při dešti v okruhu radar.':'Otherwise the clock and the forecast (settings on the Clock & weather tab), the radar when it rains nearby.',
'Střídání obrazovek':'Screen rotation','Radar i bez deště':'Radar also without rain','jinak se bez srážek v okruhu přeskočí':'otherwise skipped when it does not rain nearby','přeskočí se, když žádné neletí':'skipped when there is none',
'sekundy na obrazovku':'seconds per screen','Jas':'Brightness','Ve dne':'Day','V noci':'At night','Noční režim':'Night mode','Kdy je noc':'When is night','podle času':'by time','od západu do východu slunce':'sunset to sunrise','Od':'From','Do':'To',
'ztlumit':'dim','vypnout závěs':'curtain off','V noci jen hodiny':'Clock only at night','bez letadel a radaru':'no aircraft and radar',
'Ovládání a stav závěsu pro domácí automatizaci (Home Assistant, Node-RED…). Bez adresy serveru je MQTT vypnuté.':'Control and state of the curtain for home automation (Home Assistant, Node-RED…). MQTT is off without a server address.','Adresa serveru':'Server host','název nebo IP adresa; prázdné = vypnuto':'name or IP address; empty = off','obvykle 1883, bez šifrování (TLS)':'usually 1883, no encryption (TLS)','Jméno klienta':'Client name','každé zařízení musí mít jiné':'must differ on every device','Uživatel MQTT':'MQTT user','prázdné = bez přihlášení':'empty = no login','Heslo MQTT':'MQTT password','%topic% v úplném topicu':'%topic% in the full topic','Úplný topic (Full topic)':'Full topic','%prefix% = cmnd (příkazy), stat a tele (stavy)':'%prefix% = cmnd (commands), stat and tele (states)','přidat závěs do Home Assistantu automaticky (MQTT discovery)':'add the curtain to Home Assistant automatically (MQTT discovery)',
'Hudební režim':'Music mode','Zesílení mikrofonu':'Microphone gain','1–100; víc = závěs reaguje i na tišší zvuk (Hudba 1–4 na záložce Stav)':'1–100; higher = the curtain reacts to quieter sound too (Music 1–4 on the Status tab)','Zařízení':'Device','tato stránka':'this page','Název v síti':'Host name','adresa':'address','.local, po restartu':'.local, after a restart','Časové pásmo':'Time zone','Vlastní (POSIX TZ)':'Custom (POSIX TZ)','Formát data':'Date format','den a měsíc, rok se na šířku 20 bodů nevejde':'day and month, a year does not fit into 20 points','název nebo IP adresa; prázdné = pool.ntp.org':'name or IP address; empty = pool.ntp.org',
'Záloha nastavení':'Settings backup','Stáhnout zálohu':'Download backup','Obnovit ze souboru':'Restore from file','Aktualizace firmwaru':'Firmware update','Soubor .bin z Arduino IDE (Sketch → Export Compiled Binary).':'A .bin file from Arduino IDE (Sketch → Export Compiled Binary).',
'Nahrát':'Upload','Restart a obnovení':'Restart and reset','Restartovat':'Restart','Tovární nastavení':'Factory reset','Uložit nastavení':'Save settings','Vymyslel a vytvořil':'Designed and made by',
'Paralelní ovládání':'Parallel control','Závěsy ve skupině ukazují stejný obrázek. ESP32 se připojí k prvnímu, pošle obrázek, odpojí se a pokračuje dalším, dokola. Přidejte je tlačítkem + Skupina v seznamu nalezených závěsů (nejvýš 6).':'The curtains in the group show the same picture. The ESP32 connects to the first one, sends the picture, disconnects and goes on with the next one, round and round. Add them with the + Group button in the list of found curtains (6 at most).','Vypnout závěs':'Turn off curtain','Hudba 1':'Music 1','Hudba 2':'Music 2','Hudba 3':'Music 3','Hudba 4':'Music 4','Zapnout závěs':'Turn on curtain','Stav':'Status','Poloha':'Location','Hodiny a počasí':'Clock & weather','Displej':'Display','Systém':'System',
'Střední Evropa (Praha)':'Central Europe (Prague)',
'Na závěsu':'On the curtain','Závěs':'Curtain','Bluetooth spojení':'Bluetooth link','Nalezené závěsy':'Curtains found','Hledat závěsy':'Search for curtains',
'Je-li v dosahu více závěsů, vyber ten, který se má ovládat. Volba se zapamatuje.':'With more curtains in range, choose the one to control. The choice is remembered.','Testovací obrázek':'Test picture','Znovu připojit':'Reconnect','Zapomenout závěs':'Forget the curtain',
'Ovládat závěs':'Control the curtain','vypnuto = Bluetooth se uvolní pro aplikaci Hello Fairy':'off = Bluetooth is free for the Hello Fairy app','Adresa závěsu':'Curtain address',
'prázdné = první nalezený „Hello Fairy“, pak se zapamatuje':'empty = the first "Hello Fairy" found, then remembered','Znovu poslat obrázek':'Send the picture again',
'minuty, 0 = nikdy; vrátí obrázek po přepnutí ovladačem':'minutes, 0 = never; brings the picture back after the IR remote was used','Montáž':'Mounting',
'Když je obrázek otočený nebo zrcadlený, pusť testovací obrázek (bílý řádek nahoře i dole, barvy zleva červená → fialová) a oprav to tady.':'If the picture is turned or mirrored, show the test picture (white row at the top and bottom, colours from the left red → violet) and correct it here.',
'Otočení':'Rotation','ve směru hodinových ručiček':'clockwise','Zrcadlit vodorovně':'Mirror horizontally','Zrcadlit svisle':'Mirror vertically',
'Barva podle výšky':'Colour by altitude','červená pod 1 km, oranžová, žlutá, zelená, tyrkysová nad 9 km':'red below 1 km, orange, yellow, green, cyan above 9 km','Jinak barva letadla':'Otherwise aircraft colour',
'Hranice republiky':'State border','růžově, kde neprší':'pink, where it does not rain',
'Závěs ukazuje výřez 20 × 20 bodů kolem polohy (asi 120 × 120 km), bílý bod je poloha. Jen nejnovější snímek – animace by byla na závěs příliš pomalá.':'The curtain shows 20 × 20 points around the position (about 120 × 120 km), the white point is the position. Only the newest frame – an animation would be too slow for the curtain.',
'Barva času':'Time colour','pod časem, malým písmem':'below the time, small digits','Barva data':'Date colour',
'Závěs neumí jas jednotlivých bodů, jen barvu – proto žádné vteřiny ani stíny.':'The curtain has no per-point brightness, only colour – so no seconds and no shading.',
'sekundy na obrazovku, aspoň 10':'seconds per screen, at least 10',
'bílá':'white','červená':'red','oranžová':'orange','žlutá':'yellow','zelená':'green','tyrkysová':'cyan','modrá':'blue','fialová':'violet','růžová':'pink','Londýn':'London','Východní Evropa':'Eastern Europe','vlastní…':'custom…',
'Motivy':'Motifs','Motiv':'Motif','Vánoční knihovna':'Christmas library','Obnovit smazané motivy':'Restore deleted motifs','Moje motivy':'My motifs','Zatím žádné. Nakreslete si vlastní v editoru níže.':'None yet. Draw your own in the editor below.',
'Přehrávání':'Playback','U každého motivu zaškrtněte, jestli se má promítat. Vybrané motivy se střídají dokola v režimu Motiv (záložka Stav) a při střídání obrazovek (záložka Displej).':'Tick the motifs you want to show. The selected ones take turns in the Motif mode (Status tab) and in the screen rotation (Display tab).',
'Střídat vybrané motivy':'Go through the selected motifs','jinak svítí jen jeden, zvolený tlačítkem Zobrazit':'otherwise only the one chosen with the Show button','Vybrat vše':'Select all','Zrušit výběr':'Select none',
'Pod každým motivem jde vybrat pohyb a rychlost. Posun a blikání dělá závěs sám. Třpyt, sněžení a postupné kreslení posílá ESP32 krok za krokem, nejplynulejší jsou s překreslováním „nejrychlejší“ (záložka Závěs). Náhled je jen orientační.':'Choose a movement and its speed under each motif. Scrolling and blinking are done by the curtain itself. Twinkle, snowfall and drawing line by line are sent step by step by the ESP32 and run best with redrawing set to "fastest" (Curtain tab). The preview is only approximate.',
'Překreslování':'Redrawing','nejrychlejší posílá jen změny; když se objeví chybné body, zvolte pomalejší':'the fastest sends only changes; if wrong points appear, choose a slower one','nejrychlejší':'fastest','rychlé':'fast','pomalé, jistota':'slow, safest',
'Jeden motiv':'One motif','sekundy, aspoň 10':'seconds, at least 10',
'Editor':'Editor','Název':'Name','Můj motiv':'My motif','Vlastní barva':'Custom colour','odstín, závěs neumí jas jednotlivých bodů':'hue, the curtain has no per-point brightness',
'Kreslit':'Draw','Vyplnit plochu':'Fill area','Kapátko':'Pick colour','Živě na závěsu':'Live on the curtain','každá změna se pošle na závěs (s malým zpožděním)':'every change is sent to the curtain (with a small delay)',
'Uložit':'Save','Uložit jako nový':'Save as new','Ukázat na závěsu':'Show on the curtain','Nový':'New','Vymazat':'Clear',
'motivy vybrané v záložce Motivy':'the motifs selected on the Motifs tab'};
let lang='cs';const L=(c,e)=>lang=='en'?e:c;
// Swap every known text node / placeholder to the current language (the Czech
// original is kept on the node, so switching back works too).
function i18n(){document.documentElement.lang=lang;const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);let n;
 while(n=w.nextNode()){if(n._cs===undefined){const k=n.nodeValue.trim();if(!k||!(k in EN))continue;n._cs=n.nodeValue}
  const k=n._cs.trim();n.nodeValue=lang=='en'?n._cs.replace(k,EN[k]):n._cs}
 $$('[placeholder]').forEach(e=>{if(e._cs===undefined)e._cs=e.placeholder;e.placeholder=lang=='en'&&EN[e._cs]?EN[e._cs]:e._cs})}
async function setLang(v){lang=v;cfg.lang=v;i18n();viewDraw();mqttDraw();status();
 try{await api('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({lang:v})})}catch(e){}}
const TABS=[['stav','Stav'],['zaves','Závěs'],['motivy','Motivy'],['wifi','WiFi'],['poloha','Poloha'],['letadla','Letadla'],['radar','Radar'],['hodiny','Hodiny a počasí'],['displej','Displej'],['system','Systém']];
const TZ=[['CET-1CEST,M3.5.0,M10.5.0/3','Střední Evropa (Praha)'],['GMT0BST,M3.5.0/1,M10.5.0','Londýn'],['EET-2EEST,M3.5.0/3,M10.5.0/4','Východní Evropa'],['UTC0','UTC'],['','vlastní…']];
let cfg={};
const SCR={'clock':'hodiny','aircraft':'letadlo','radar':'radar','setup AP':'nastavení WiFi','connecting':'připojování','IP address':'IP adresa','off (night)':'vypnuto (noc)','off':'vypnuto','forecast':'předpověď','test':'test','motif':'motiv','editor':'editor'};
const COLS=[[255,'bílá'],[0,'červená'],[15,'oranžová'],[30,'žlutá'],[60,'zelená'],[90,'tyrkysová'],[120,'modrá'],[140,'fialová'],[160,'růžová']];
$$('select.col').forEach(e=>e.innerHTML=COLS.map(([v,n])=>`<option value="${v}">${n}</option>`).join(''));
const CST={disabled:['vypnuto','disabled'],idle:['čeká na první obrázek','waiting for the first picture'],scanning:['hledám závěs…','searching…'],connecting:['připojuji…','connecting…'],ready:['připojeno','connected'],sending:['posílám obrázek…','sending a picture…'],backoff:['čekám na další pokus','waiting for the next attempt'],group:['skupina – vše odesláno','group – all up to date']};
const CERR={notFound:['závěs nenalezen – je zapnutý? není připojený telefon s aplikací?','curtain not found – is it on? is a phone with the app connected?'],connect:['připojení selhalo','connection failed'],mtu:['malé MTU – obrázek se nevejde','MTU too small for a picture'],service:['zařízení není Hello Fairy','the device is not a Hello Fairy'],subscribe:['nelze zapnout odpovědi','notifications failed'],write:['posílání obrázku přerušeno','picture upload interrupted'],noAck:['závěs nepotvrdil příkaz','the curtain did not confirm'],ping:['závěs neodpovídá','the curtain does not answer'],disconnected:['spojení se přerušilo','the link dropped']};
// Curtain colour byte -> CSS colour (0..180 = hue/2, 255 white, 254 off)
const pxCss=c=>c==255?'#fff':c==254?'#1d1f23':`hsl(${c*2},100%,55%)`;
function preview(hex){const cv=$('#pv'),g=cv.getContext('2d'),n=20,d=cv.width/n;g.clearRect(0,0,cv.width,cv.height);
 for(let i=0;i<400;i++){const c=hex?parseInt(hex.substr(i*2,2),16):254;g.fillStyle=pxCss(c);g.beginPath();g.arc((i%n+.5)*d,(Math.floor(i/n)+.5)*d,d*.36,0,7);g.fill()}}
// One click: remember the curtain and connect to it (no Save needed)
async function chooseCurtain(a){try{await api('/api/curtain/select',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr:a})});
 cfg.fairyMac=a;$('[data-k=fairyMac]').value=a;cfg.fairyOn=true;$('[data-k=fairyOn]').checked=true;toast(L('Přepínám na závěs ','Switching to curtain ')+a);status()}catch(e){toast(L('Chyba: ','Error: ')+e.message)}}
async function curtainScan(){await post('/api/curtain/scan');setTimeout(status,300)}
async function groupSet(a,add){try{cfg=await api('/api/curtain/group',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({addr:a,add})});
 toast(add?L('Přidáno do skupiny','Added to the group'):L('Odebráno ze skupiny','Removed from the group'));status()}catch(e){toast(L('Chyba: ','Error: ')+e.message)}}
function groupDraw(c){const g=c.group||[],esc=t=>String(t||'?').replace(/[<&"']/g,'');
 $('#grp').innerHTML=g.length?g.map(d=>{const er=d.error?(CERR[d.error]||[d.error,d.error]):null;
  const st=!d.found?L('nenalezen, hledám…','not found, searching…'):d.upToDate?L('aktuální','up to date')+(d.okAgo!==undefined?` · ${L('před','')} ${d.okAgo} s${lang=='en'?' ago':''}`:''):er?L('chyba: ','error: ')+L(er[0],er[1]):L('čeká na odeslání','waiting to be sent');
  return `<div><span>${esc(d.name||'Hello Fairy')} <span class="mut">${esc(d.addr)}${d.found?' · '+d.rssi+' dBm':''}</span><br><span class="mut">${st}</span></span><button class="btn bad" onclick="groupSet('${esc(d.addr)}',false)">${L('Odebrat','Remove')}</button></div>`}).join('')
  :`<div class="mut">${L('prázdná – ovládá se jeden závěs','empty – one curtain is controlled')}</div>`}
function seenDraw(c){const on=['ready','sending'].includes(c.state),sel=(cfg.fairyMac||'').toLowerCase(),esc=t=>String(t||'?').replace(/[<&"']/g,'');
 const grp=(cfg.fairyGroup||[]).map(x=>x.toLowerCase()),gm=grp.length>0;
 const l=c.seen||[];$('#seen').innerHTML=l.length?l.map(d=>{const a=d.addr.toLowerCase(),cur=!gm&&on&&a==(c.addr||'').toLowerCase(),inG=grp.includes(a);
  return `<div><span>${esc(d.name)} <span class="mut">${esc(d.addr)} · ${d.rssi} dBm</span></span>`+(gm?'':cur?`<span class="tag">${L('připojeno','connected')}</span>`:
  `<button class="btn${a==sel?' sec':''}" onclick="chooseCurtain('${esc(d.addr)}')">${a==sel?L('Připojit','Connect'):L('Přepnout','Switch')}</button>`)+
  `<button class="btn sec" onclick="groupSet('${esc(d.addr)}',${!inG})">${inG?'− ':'+ '}${L('Skupina','Group')}</button></div>`}).join('')
  :`<div class="mut">${L('zatím žádný závěs nenalezen','no curtain found yet')}</div>`;
 $('#seenAge').textContent=c.scanning?L('hledám…','searching…'):(c.scanAgo!==undefined?L('hledáno před ','searched ')+fmtAgo(c.scanAgo)+(lang=='en'?' ago':''):'');
 $('#scanBtn').disabled=!!c.scanning||c.state=='scanning'||c.state=='connecting'}
function fmtAgo(s){return s<60?s+' s':s<3600?Math.floor(s/60)+' min':Math.floor(s/3600)+' h'}
const SRC=['ČHMÚ','ČHMÚ','RainViewer'];
function toast(t,ms){const e=$('#toast');e.textContent=t;e.classList.add('on');clearTimeout(e.t);e.t=setTimeout(()=>e.classList.remove('on'),ms||2200)}
async function api(u,o){const r=await fetch(u,o);if(!r.ok)throw new Error(await r.text()||r.status);const t=await r.text();try{return JSON.parse(t)}catch(e){return t}}
async function post(u,b){try{await api(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b||{})});toast(L('Hotovo','Done'))}catch(e){toast(L('Chyba: ','Error: ')+e.message)}}
function tab(id){$$('section').forEach(s=>s.classList.toggle('on',s.id=='s-'+id));$$('nav button').forEach(b=>b.classList.toggle('on',b.dataset.t==id));
 $('#savebar').style.display=['stav','wifi'].includes(id)?'none':'flex';location.hash=id;if(id=='wifi')scan();if(id=='motivy')motifsLoad()}
$('#nav').innerHTML=TABS.map(([i,t])=>`<button data-t="${i}">${t}</button>`).join('');
$$('nav button').forEach(b=>b.onclick=()=>tab(b.dataset.t));
function fill(){$$('[data-k]').forEach(e=>{const v=cfg[e.dataset.k];if(v===undefined)return;
 if(e.type=='checkbox')e.checked=v;else e.value=String(v)});
 bdv.textContent=cfg.brightDay+' %';bnv.textContent=cfg.brightNight+' %';mgv.textContent=cfg.musicGain+' %';$('#hn').textContent=cfg.hostname;
 const t=$('#tzsel');t.innerHTML=TZ.map(([v,n])=>`<option value="${v}">${n}</option>`).join('');
 t.value=TZ.some(z=>z[0]==cfg.tz)?cfg.tz:'';t.onchange=()=>{if(t.value)$('[data-k=tz]').value=t.value};
 lang=cfg.lang=='en'?'en':'cs';i18n()}
function collect(){const o={};$$('[data-k]').forEach(e=>{const k=e.dataset.k;let v;
 if(e.type=='checkbox')v=e.checked;else if(e.dataset.type=='bool')v=e.value=='true';else if(e.dataset.type=='int'||e.type=='range')v=parseInt(e.value);
 else if(e.type=='number')v=e.step&&e.step.includes('.')?parseFloat(e.value):parseInt(e.value);else v=e.value;
 if(typeof v=='number'&&isNaN(v))return;o[k]=v});return o}
// Top view of the radius (circle) and the viewing sector, north up.
function viewDraw(){const q=k=>$(`[data-k=${k}]`),R=90;
 const on=q('viewOn').checked,dir=+q('viewDir').value||0,half=+q('viewHalf').value||30,rng=+q('viewRange').value||5,rad=+q('planeRadius').value||10;
 const m=Math.max(rng,rad),rr=rad/m*R,vr=rng/m*R;
 // bearing b (0 = north, clockwise) -> SVG point (y grows downwards)
 const pt=(b,r)=>[(r*Math.sin(b*Math.PI/180)).toFixed(1),(-r*Math.cos(b*Math.PI/180)).toFixed(1)];
 const [x1,y1]=pt(dir-half,vr),[x2,y2]=pt(dir+half,vr),large=2*half>180?1:0;
 let s=`<circle r="${rr}" fill="none" stroke="currentColor" stroke-opacity=".4"/>`;
 if(on)s+=`<path d="M0 0L${x1} ${y1}A${vr} ${vr} 0 ${large} 1 ${x2} ${y2}Z" fill="#3b82f6" fill-opacity=".35" stroke="#3b82f6"/>`;
 s+=`<circle r="3" fill="#22c55e"/><text y="-96" text-anchor="middle" font-size="14" fill="currentColor">${L('S','N')}</text><text x="100" y="5" text-anchor="middle" font-size="14" fill="currentColor">${L('V','E')}</text><text y="108" text-anchor="middle" font-size="14" fill="currentColor">${L('J','S')}</text><text x="-100" y="5" text-anchor="middle" font-size="14" fill="currentColor">${L('Z','W')}</text>`;
 s+=`<text x="${(rr*0.72).toFixed(0)}" y="${(rr*0.72+12).toFixed(0)}" font-size="11" fill="currentColor" fill-opacity=".6">${rad} km</text>`;
 if(on)s+=`<text x="${pt(dir,vr+12)[0]}" y="${+pt(dir,vr+12)[1]+4}" text-anchor="middle" font-size="11" fill="#3b82f6">${rng} km</text>`;
 $('#viewSvg').innerHTML=s}
// Example of a command with the topics typed in; the password is never sent back
function mqttDraw(){const q=k=>$(`[data-k=${k}]`).value.trim(),t=(q('mqttFull')||'%prefix%/%topic%/').replace(/%prefix%/g,'cmnd').replace(/%topic%/g,q('mqttTopic')||'…').replace(/\/*$/,'/');
 $('#mqex').textContent=L('Příklad: topic ','Example: topic ')+t+'power'+L(', zpráva ON nebo OFF',', message ON or OFF');
 $('#mqpw').textContent=cfg.mqttPassSet?L('uloženo; prázdné = beze změny','saved; empty = unchanged'):L('nenastaveno','not set')}
function mqttFill(){$('[data-k=mqttPass]').value='';mqttDraw()}
const MQE={unreachable:['server neodpovídá','the server does not answer'],login:['špatný uživatel nebo heslo','wrong user or password'],client:['server odmítl jméno klienta','the server refused the client name'],refused:['server odmítl spojení','the server refused the connection'],memory:['málo paměti','not enough memory']};
async function load(){cfg=await api('/api/config');fill();mqttFill();viewDraw()}
async function save(){try{cfg=await api('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(collect())});fill();mqttFill();viewDraw();toast(L('Uloženo','Saved'))}catch(e){toast(L('Chyba: ','Error: ')+e.message)}}
const kv=(el,rows)=>el.innerHTML=rows.map(([k,v])=>`<b>${k}</b><span>${v}</span>`).join('');
async function status(){try{const s=await api('/api/status');
 $('#sub').textContent=`${s.time||'--:--'} · ${s.wifi.connected?s.wifi.ip:L('bez WiFi','no WiFi')} · ${s.fw}`;
 const p=s.plane,r=s.radar,f=s.forecast,off=L('vypnuto','off'),dl=L('stahuji…','downloading…');
 kv($('#st'),[[L('Čas','Time'),s.time?`${s.time} ${s.date}`:L('zatím nenastaven','not set yet')],[L('Obrazovka','Screen'),(lang=='en'?s.screen:(SCR[s.screen]||s.screen))+(s.night?L(' · noc',' · night'):'')],
  [L('Letadlo','Aircraft'),p.nearby?`${p.callsign||p.reg||p.hex} ${p.type} · ${p.distKm.toFixed(1)} km · ${p.altM} m · ${p.speedKmh} km/h${p.count>1?` · +${p.count-1} ${L('další','more')}`:''}`:(p.on?L('žádné v okruhu','none in range'):off)],
  ['Radar',r.noPsram?L('nejde – deska nemá přídavnou paměť (PSRAM)','not available – the board has no extra memory (PSRAM)'):r.on?(r.frames?`${SRC[r.src]||''} · ${r.frames} ${L('snímků','frames')}, ${L('poslední','newest')} ${r.newest}`:dl):off],
  [L('Počasí','Weather'),f.on?(f.temp!==undefined?`${L('teď','now')} ${f.temp} °C · ${L('dnes','today')} ${f.todayMax}/${f.todayMin} · ${L('zítra','tomorrow')} ${f.tomorrowMax}/${f.tomorrowMin} °C`:dl):off],
  [L('Déšť v okruhu','Rain nearby'),r.nearby?`${L('ano','yes')} – ${r.nearestKm} km, ${L('až','up to')} ${r.maxDbz} dBZ`:L('ne','no')],
  [L('Paměť','Memory'),`${Math.round(s.heap/1024)} kB ${L('volné, největší blok','free, largest block')} ${Math.round(s.heapMax/1024)} kB`],[L('Běží','Uptime'),fmtUp(s.uptime)]].filter((x,i)=>!s.lite||i<2||i>5));
 const c=s.curtain||{},cs=CST[c.state]||[c.state,c.state];
 if(s.fx&&s.frame){const k=s.frame+s.fx+s.fxSpeed;if(!PVF||PVF.k!=k){PVF=fxNew(hexToPx(s.frame),s.fx,s.fxSpeed);PVF.k=k}}else{PVF=null;preview(s.frame)}
 $('#pvt').textContent=(lang=='en'?s.screen:(SCR[s.screen]||s.screen))+' · '+L(cs[0],cs[1]);
 const er=c.error?(CERR[c.error]||[c.error,c.error]):null;
 kv($('#cst'),[[L('Stav','State'),L(cs[0],cs[1])+(c.connectedS!==undefined?` (${fmtUp(c.connectedS)})`:'')],[L('Závěs','Curtain'),c.addr?`${c.name||''} ${c.addr} · ${c.rssi} dBm`:'–'],
  [L('Typ','Type'),c.fw?`fw ${c.fw} · ${c.model} · ${c.leds} LED ${c.cols}×${c.rows}`+(c.mismatch?L(' · POZOR: není to závěs 20×20',' · WARNING: not the 20×20 curtain'):''):'–'],
  ['MTU',c.mtu||'–'],[L('Obrázky','Pictures'),`${c.uploads||0} ${L('odesláno','sent')}`+(c.uploadFails?`, ${c.uploadFails} ${L('přerušeno','interrupted')}`:'')+(c.lastUploadAgo!==undefined?` · ${L('poslední před','last')} ${c.lastUploadAgo} s (${(c.lastUploadMs/1000).toFixed(1)} s${c.lastKind?', '+L({full:'celý',lit:'celý, rychle',changes:'jen změny'}[c.lastKind]||'',{full:'whole',lit:'whole, fast',changes:'changes only'}[c.lastKind]||''):''}${c.lastSteps?`, ${L('potvrzeno','answered')} ${c.lastAcks}/${c.lastSteps}`:''})`:'')],
  [L('Napájení','Power'),(c.power?L('zapnuto','on'):L('vypnuto','off'))+` · ${L('jas','brightness')} ${c.bright} %`],
  [L('Poslední chyba','Last error'),er?`${L(er[0],er[1])} (${L('před','')} ${c.errorAgo} s${lang=='en'?' ago':''})`:'–']]);
 seenDraw(c);groupDraw(c);
 const q=s.mqtt||{},qe=MQE[q.error];kv($('#mqst'),[[L('Stav','State'),!q.on?L('vypnuto','off'):q.connected?L('připojeno','connected'):qe?L(qe[0],qe[1]):L('připojuji…','connecting…')]]);
 const w=s.wifi;kv($('#wst'),[[L('Stav','State'),w.connected?L('připojeno','connected'):(w.ap?L('vlastní síť ','own network ')+w.apSsid:L('připojuji…','connecting…'))],[L('Síť','Network'),w.ssid||'–'],[L('Adresa','Address'),w.connected?`${w.ip} (${cfg.hostname||''}.local)`:'–'],[L('Signál','Signal'),w.connected?w.rssi+' dBm':'–']]);
 pwrOff=!!s.off;const pb=$('#pwr');pb.textContent=pwrOff?L('Zapnout závěs','Turn on curtain'):L('Vypnout závěs','Turn off curtain');pb.className='btn'+(pwrOff?'':' bad');
 musOn=+s.music||0;$$('#mus button').forEach(b=>{const m=+b.dataset.mm,on=m==musOn;b.textContent=L('Hudba ','Music ')+m;b.className='btn'+(on?'':' sec');b.disabled=pwrOff;
  b.title=on?L('Znovu kliknout = vypnout hudební režim','Click again to turn music mode off'):L('Hudební režim '+m+': závěs reaguje na zvuk','Music mode '+m+': the curtain reacts to sound')});
 if(musOn)$('#pvt').textContent+=L(' · hudba ',' · music ')+musOn;
 $$('#modes button').forEach(b=>b.classList.toggle('on',b.dataset.m==s.mode));radarLock(r.noPsram);liteLock(s.lite)}catch(e){$('#sub').textContent=L('zařízení neodpovídá','the device does not answer')}}
// Without PSRAM there is no radar: grey out everything that would choose it.
function radarLock(no){const b=$('#modes [data-m=RADAR]');b.disabled=no;b.title=no?L('Deska nemá přídavnou paměť (PSRAM)','The board has no extra memory (PSRAM)'):'';
 $$('#s-radar [data-k],[data-k=rotRadar],[data-k=rotRadarDry]').forEach(e=>e.disabled=no);$('#radarNo').hidden=!no}
// Lite build (classic ESP32): no aircraft, radar or forecast - hide them.
function liteLock(on){on=!!on;$$('nav [data-t=letadla],nav [data-t=radar],#modes [data-m=PLANE],#modes [data-m=RADAR],#modes [data-m=FORECAST],#fcCard,#autoCard').forEach(e=>e.hidden=on);
 $$('[data-k=rotForecast],[data-k=rotRadar],[data-k=rotRadarDry],[data-k=rotPlane]').forEach(e=>e.closest('.row').hidden=on)}
function fmtUp(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?d+' d ':'')+h+' h '+m+' min'}
$$('#modes button').forEach(b=>b.onclick=async()=>{await post('/api/mode',{mode:b.dataset.m});status()});
let pwrOff=false;async function power(){await post('/api/power',{on:pwrOff});status()}
let musOn=0;async function music(m){await post('/api/music',{mode:m==musOn?0:m});status()}
// The list comes from a scan made before the set-up network opened –
// scanning now would disconnect this phone, so the button only shows it.
async function scan(){$('#nets').innerHTML=`<div class="mut">${L('načítám…','loading…')}</div>`;
 try{const r=await api('/api/scan');const nets=(r.networks||[]).sort((a,b)=>b.rssi-a.rssi);
  const age=r.ageS!==undefined?`<div class="mut">${L('sítě nalezené před spuštěním nastavovací sítě, před','networks found before the set-up network started,')} ${fmtAge(r.ageS)}${lang=='en'?' ago':''}</div>`:'';
  $('#nets').innerHTML=age+(nets.map(n=>`<div data-s="${encodeURIComponent(n.ssid)}">${n.open?'🔓':'🔒'} ${n.ssid.replace(/</g,'&lt;')} <span class="mut">${n.rssi} dBm</span></div>`).join('')||`<div class="mut">${L('nic nenalezeno','nothing found')}</div>`);
  $$('#nets div[data-s]').forEach(d=>d.onclick=()=>{$('#wssid').value=decodeURIComponent(d.dataset.s);$('#wpass').focus()})}
 catch(e){$('#nets').innerHTML=`<div class="mut">${L('seznam nelze načíst','the list cannot be loaded')}</div>`}}
function fmtAge(s){return s<60?s+' s':s<3600?Math.round(s/60)+' min':Math.round(s/3600)+' h'}
let wifiBusy=0;async function wifiConnect(){if(wifiBusy)return;const ssid=$('#wssid').value.trim();if(!ssid){toast(L('Zadej název sítě','Enter the network name'));return}wifiBusy=1;setTimeout(()=>wifiBusy=0,8000);
 await post('/api/wifi',{ssid,pass:$('#wpass').value});toast(L('Zařízení se přepíná na domácí WiFi (na závěsu zelená ikona WiFi). Tato síť se teď odpojí, stránka pak bude na esp32-fairy-curtain.local.','The device switches to the home WiFi (green WiFi sign on the curtain). This network will now disconnect, the page will then be at esp32-fairy-curtain.local.'),8000)}
let gt;$('#q').oninput=()=>{clearTimeout(gt);gt=setTimeout(geo,400)};
async function geo(){const q=$('#q').value.trim();if(q.length<2){$('#geo').innerHTML='';return}
 try{const r=await (await fetch('https://geocoding-api.open-meteo.com/v1/search?count=6&language='+lang+'&name='+encodeURIComponent(q))).json();
  $('#geo').innerHTML=(r.results||[]).map(p=>`<div data-lat="${p.latitude}" data-lon="${p.longitude}" data-n="${p.name}">${p.name} <span class="mut">${[p.admin1,p.country].filter(Boolean).join(', ')}</span></div>`).join('')||`<div class="mut">${L('nic','nothing')}</div>`;
  $$('#geo div[data-lat]').forEach(d=>d.onclick=()=>{$('[data-k=lat]').value=(+d.dataset.lat).toFixed(4);$('[data-k=lon]').value=(+d.dataset.lon).toFixed(4);$('[data-k=place]').value=d.dataset.n;$('#geo').innerHTML='';toast(L('Vybráno – nezapomeň Uložit','Selected – do not forget to Save'))})}
 catch(e){$('#geo').innerHTML=`<div class="mut">${L('hledání potřebuje internet','the search needs internet')}</div>`}}
async function importCfg(inp){const f=inp.files[0];if(!f)return;try{cfg=await api('/api/import',{method:'POST',headers:{'Content-Type':'application/json'},body:await f.text()});fill();mqttFill();toast(L('Obnoveno','Restored'))}catch(e){toast(L('Chyba: ','Error: ')+e.message)}inp.value=''}
function ota(){const f=$('#fw').files[0];if(!f){toast(L('Vyber soubor .bin','Choose a .bin file'));return}const x=new XMLHttpRequest(),p=$('#fwp');p.hidden=false;
 x.upload.onprogress=e=>p.value=e.loaded/e.total*100;x.onload=()=>toast(x.status==200?L('Nahráno, restartuji…','Uploaded, restarting…'):L('Chyba: ','Error: ')+x.responseText);
 const d=new FormData();d.append('firmware',f);x.open('POST','/update');x.send(d)}
// ---------------------------------------------------------------- motifs ---
let MOT=null;const TH={};
const hexToPx=h=>{const a=[];for(let i=0;i<400;i++)a.push(parseInt(h.substr(i*2,2),16));return a};
const pxToHex=a=>a.map(c=>c.toString(16).padStart(2,'0')).join('');
function drawPx(cv,px){const g=cv.getContext('2d'),d=cv.width/20;g.clearRect(0,0,cv.width,cv.height);
 for(let i=0;i<400;i++){const c=px[i];g.fillStyle=pxCss(c);g.beginPath();g.arc((i%20+.5)*d,(Math.floor(i/20)+.5)*d,d*(c==254?.18:.4),0,7);g.fill()}}
async function thumb(id){if(!TH[id]){const m=await api('/api/motif?id='+id);TH[id]=hexToPx(m.px)}return TH[id]}
// Movement of a motif (numbers as in effects.h). The page only imitates it.
const FXN=[['bez pohybu','no movement'],['doleva','left'],['doprava','right'],['nahoru','up'],['dolů','down'],['blikání','blinking'],['třpyt','twinkle'],['sněžení','snowfall'],['postupně','line by line']];
const FXS=[['pomalu','slow'],['středně','medium'],['rychle','fast']];
const fxOpt=(a,v)=>a.map((t,i)=>`<option value="${i}"${i==v?' selected':''}>${L(t[0],t[1])}</option>`).join('');
const rnd=n=>Math.floor(Math.random()*n);
function fxNew(px,fx,speed){return{px,fx,ms:(fx>5?[1500,800,300]:fx==5?[900,500,250]:[400,200,100])[speed]||800,n:0,t:0,fl:Array.from({length:14},()=>[rnd(20),rnd(20)])}}
function fxStep(o){const p=o.px,n=o.n++;
 if(o.fx<5){const s=n%20,q=o.fx==1?[s,0]:o.fx==2?[20-s,0]:o.fx==3?[0,s]:[0,20-s];return p.map((_,i)=>p[((i/20|0)+q[1])%20*20+(i%20+q[0])%20])}
 if(o.fx==5)return n%2?new Array(400).fill(254):p;
 const lit=[];p.forEach((c,i)=>{if(c!=254)lit.push(i)});const f=p.slice();if(!lit.length&&o.fx!=7)return f;
 if(o.fx==6){for(let k=Math.min(36,Math.max(3,lit.length/10|0));k--;){const i=lit[rnd(lit.length)];f[i]=p[i]==255?254:255}}
 else if(o.fx==7){const over=400-lit.length<100;o.fl.forEach(k=>{if(++k[1]>19){k[1]=0;k[0]=rnd(20)}const i=k[1]*20+k[0];if(over||p[i]==254)f[i]=255})}
 else{const a=lit[0]/20|0,b=lit[lit.length-1]/20|0,e=(a+n%(b-a+9)+1)*20;for(let i=e;i<400;i++)f[i]=254}
 return f}
const FXT={};let PVF=null;                       // running previews: tiles by motif id, status page
function fxTile(m){delete FXT[m.id];const c=$(`.mt[data-id="${m.id}"] canvas`),px=TH[m.id];if(!c||!px)return;drawPx(c,px);if(m.fx)FXT[m.id]=fxNew(px,m.fx,m.speed)}
setInterval(()=>{if(document.hidden)return;const t=Date.now();
 if($('#s-motivy').classList.contains('on'))for(const id in FXT){const o=FXT[id];if(t-o.t<o.ms)continue;const c=$(`.mt[data-id="${id}"] canvas`);if(c){o.t=t;drawPx(c,fxStep(o))}}
 if(PVF&&t-PVF.t>=PVF.ms){PVF.t=t;preview(pxToHex(fxStep(PVF)))}},100);
// Selection for the playback; ticking a motif switches the playback on.
const motSel=b=>api('/api/motif/select',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
function motCyc(on){cfg.motifCycle=on;$('[data-k=motifCycle]').checked=on;const a=MOT.builtin.concat(MOT.user),n=a.filter(m=>m.on).length;
 $('#mselcnt').textContent=L('Vybráno','Selected')+` ${n} / ${a.length}`}
async function motSelAll(all){try{const r=await motSel({all});MOT.builtin.concat(MOT.user).forEach(m=>m.on=all);$$('.ms input').forEach(c=>c.checked=all);motCyc(r.cycle)}catch(e){toast(L('Chyba: ','Error: ')+e.message)}}
function tile(m,user){const d=document.createElement('div');d.className='mt'+(MOT.chosen==m.id?' on':'');d.dataset.id=m.id;
 const nm=String(m.name).replace(/</g,'&lt;'),own=user||!m.fixed;   // fixed = "PF <year>", drawn in code
 d.innerHTML=`<canvas width="100" height="100"></canvas><label class="ms"><input type="checkbox"${m.on?' checked':''}> ${nm}${m.edited?` <span class="mut" title="${L('upraveno','edited')}">✎</span>`:''}</label><select data-a="fx" aria-label="${L('Pohyb','Movement')}">${fxOpt(FXN,m.fx)}</select><select data-a="sp" aria-label="${L('Rychlost','Speed')}"${m.fx?'':' hidden'}>${fxOpt(FXS,m.speed)}</select><div class="mb"><button data-a="show">${L('Zobrazit','Show')}</button><button data-a="edit">${own?L('Upravit','Edit'):L('Upravit kopii','Edit a copy')}</button>${m.edited?`<button data-a="orig" title="${L('Vrátit původní obrázek','Back to the original picture')}">${L('Originál','Original')}</button>`:''}<button data-a="del">${L('Smazat','Delete')}</button></div>`;
 if(m.edited)d.querySelector('[data-a=orig]').onclick=async()=>{if(!confirm(L('Vrátit motivu ','Put back the original picture of ')+m.name+L(' původní obrázek? Úpravy se ztratí.','? The edits are lost.')))return;
  try{await api('/api/motif/reset',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:m.id})});toast(L('Vráceno','Restored'))}catch(e){toast(L('Chyba: ','Error: ')+e.message);return}
  delete TH[m.id];if(ed.id==m.id){ed.px=(await thumb(m.id)).slice();edDraw()}motifsLoad()};
 d.querySelector('.ms input').onchange=async e=>{const on=e.target.checked;try{const r=await motSel({id:m.id,on});m.on=on;motCyc(r.cycle)}catch(x){e.target.checked=!on;toast(L('Chyba: ','Error: ')+x.message)}};
 const fs=d.querySelector('[data-a=fx]'),ss=d.querySelector('[data-a=sp]');
 fs.onchange=ss.onchange=async()=>{const fx=+fs.value,speed=+ss.value;
  try{await api('/api/motif/fx',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:m.id,fx,speed})});m.fx=fx;m.speed=speed;fxTile(m)}
  catch(x){fs.value=m.fx;ss.value=m.speed;toast(L('Chyba: ','Error: ')+x.message)}
  ss.hidden=!+fs.value};
 d.querySelector('[data-a=show]').onclick=async()=>{await post('/api/motif/show',{id:m.id});motCyc(false);MOT.chosen=m.id;$$('.mt').forEach(t=>t.classList.toggle('on',t.dataset.id==m.id));status()};
 d.querySelector('[data-a=edit]').onclick=async()=>{const px=await thumb(m.id);ed.px=px.slice();ed.id=own?m.id:null;
  $('#ename').value=own?m.name:m.name+L(' (kopie)',' (copy)');edDraw();edInfo();$('#ecv').scrollIntoView({behavior:'smooth'})};
 d.querySelector('[data-a=del]').onclick=async()=>{if(!confirm(L('Smazat motiv ','Delete the motif ')+m.name+'?'+(user?'':
   L(' Z knihovny jde kdykoli obnovit.',' It can be restored to the library any time.'))))return;
  try{await api('/api/motif/delete',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:m.id})});toast(L('Smazáno','Deleted'))}
  catch(e){toast(String(e.message).includes('last')?L('Poslední motiv nejde smazat','The last motif cannot be deleted'):L('Chyba: ','Error: ')+e.message);return}
  delete FXT[m.id];if(user){delete TH[m.id];if(ed.id==m.id){ed.id=null;edInfo()}}motifsLoad()};
 return d}
async function motifsRestore(){try{const r=await api('/api/motif/restore',{method:'POST'});toast(L('Obnoveno: ','Restored: ')+r.restored)}catch(e){toast(L('Chyba: ','Error: ')+e.message)}motifsLoad()}
async function motifsLoad(){try{MOT=await api('/api/motifs')}catch(e){return}
 const lib=$('#mlib'),us=$('#muser');lib.innerHTML='';us.innerHTML='';
 MOT.builtin.forEach(m=>lib.appendChild(tile(m,false)));MOT.user.forEach(m=>us.appendChild(tile(m,true)));
 motCyc(MOT.cycle);$('#mcnt').textContent=`${MOT.user.length}/${MOT.userMax}`;$('#mnone').hidden=MOT.user.length>0;
 $('#mrest').hidden=!MOT.hidden;$('#mhid').textContent=MOT.hidden?L('smazáno: ','deleted: ')+MOT.hidden:'';
 for(const k in FXT)delete FXT[k];
 for(const m of MOT.builtin.concat(MOT.user)){try{await thumb(m.id);fxTile(m)}catch(e){}}}
// Editor: 20x20 colour bytes (0..180 hue/2, 254 off, 255 white)
const ed={px:new Array(400).fill(254),id:null,col:255,tool:'pen',down:false,t:0};
function edDraw(){drawPx($('#ecv'),ed.px);const g=$('#ecv').getContext('2d'),d=20;g.strokeStyle='rgba(255,255,255,.06)';
 for(let i=1;i<20;i++){g.beginPath();g.moveTo(i*d,0);g.lineTo(i*d,400);g.moveTo(0,i*d);g.lineTo(400,i*d);g.stroke()}}
function edInfo(){$('#einfo').textContent=ed.id!=null&&ed.id<100?L('Upravujete motiv z vánoční knihovny – Uložit ho přepíše (původní obrázek vrátí tlačítko Originál).','Editing a Christmas library motif – Save overwrites it (the Original button puts the original back).'):
 ed.id!=null?L('Upravujete uložený motiv – Uložit ho přepíše.','Editing a saved motif – Save overwrites it.'):L('Nový motiv – Uložit ho přidá do Mých motivů.','New motif – Save adds it to My motifs.')}
function edPal(){const p=$('#epal'),cs=[[254,L('zhasnuto','off')]].concat(COLS.map(([v,n])=>[v,L(n,EN[n]||n)]));
 p.innerHTML=cs.map(([v,n])=>`<b data-c="${v}" title="${n}" style="background:${v==254?'repeating-linear-gradient(45deg,#1d1f23 0 4px,#3a3d44 4px 8px)':pxCss(v)}"></b>`).join('')+`<b data-c="hue" title="${L('vlastní','custom')}" id="ehueb"></b>`;
 $$('#epal b').forEach(b=>b.onclick=()=>{ed.col=b.dataset.c=='hue'?+$('#ehue').value:+b.dataset.c;edPalOn()});edPalOn()}
function edPalOn(){$('#ehueb').style.background=pxCss(+$('#ehue').value);
 $$('#epal b').forEach(b=>b.classList.toggle('on',b.dataset.c=='hue'?(![254,...COLS.map(c=>c[0])].includes(ed.col)):+b.dataset.c==ed.col))}
$('#ehue').oninput=()=>{ed.col=+$('#ehue').value;edPalOn()};
$$('#etools button').forEach(b=>b.onclick=()=>{ed.tool=b.dataset.t;$$('#etools button').forEach(x=>x.classList.toggle('on',x==b))});
function edCell(e){const r=$('#ecv').getBoundingClientRect(),x=Math.floor((e.clientX-r.left)/r.width*20),y=Math.floor((e.clientY-r.top)/r.height*20);
 return x>=0&&y>=0&&x<20&&y<20?y*20+x:-1}
function edFill(i,to){const from=ed.px[i];if(from==to)return;const st=[i];
 while(st.length){const k=st.pop();if(ed.px[k]!=from)continue;ed.px[k]=to;const x=k%20,y=(k/20)|0;
  if(x>0)st.push(k-1);if(x<19)st.push(k+1);if(y>0)st.push(k-20);if(y<19)st.push(k+20)}}
function edApply(e){const i=edCell(e);if(i<0)return;
 if(ed.tool=='pick'){ed.col=ed.px[i];if(ed.col<=180)$('#ehue').value=ed.col;edPalOn();return}
 if(ed.tool=='fill'){if(e.type!='pointerdown')return;edFill(i,ed.col)}else{if(ed.px[i]==ed.col)return;ed.px[i]=ed.col}
 edDraw();edLive()}
const cv=$('#ecv');
cv.onpointerdown=e=>{ed.down=true;cv.setPointerCapture(e.pointerId);edApply(e)};
cv.onpointermove=e=>{if(ed.down&&ed.tool=='pen')edApply(e)};
cv.onpointerup=cv.onpointercancel=()=>ed.down=false;
function edLive(){if(!$('#elive').checked)return;clearTimeout(ed.t);ed.t=setTimeout(()=>api('/api/motif/preview',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({px:pxToHex(ed.px)})}).catch(()=>{}),800)}
async function edPreview(){await post('/api/motif/preview',{px:pxToHex(ed.px)})}
function edClear(){ed.px.fill(254);edDraw();edLive()}
function edNew(){ed.px.fill(254);ed.id=null;$('#ename').value='';edDraw();edInfo()}
async function edSave(asNew){const name=$('#ename').value.trim();if(!name){toast(L('Zadejte název','Enter a name'));$('#ename').focus();return}
 const b={name,px:pxToHex(ed.px)};if(!asNew&&ed.id!=null)b.id=ed.id;
 try{const r=await api('/api/motif/save',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
  ed.id=r.id;TH[r.id]=ed.px.slice();edInfo();toast(L('Uloženo','Saved'));motifsLoad()}
 catch(e){const t=String(e.message);toast(t.includes('full')?L('Paměť je plná, nejdřív nějaký motiv smažte','Memory full, delete a motif first'):
  t.includes('flash')?L('Paměť je plná, smažte vlastní motiv nebo vraťte nějaký originál','Memory full, delete an own motif or put back an original'):
  t.includes('not editable')?L('Tento motiv nejde přepsat – uložte ho jako nový','This motif cannot be overwritten – save it as new'):L('Chyba: ','Error: ')+t)}}
edPal();edDraw();edInfo();
tab(location.hash.slice(1)||'stav');load().then(()=>{if($('#s-motivy').classList.contains('on'))motifsLoad();status()});setInterval(status,2000);
</script></body></html>)HTML";
