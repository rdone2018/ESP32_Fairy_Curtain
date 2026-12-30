# ESP32 Fairy Curtain

**Česky** | [English](README_EN.md)

Hodiny, letadla v okolí, počasí a srážkový radar na **vánočním LED závěsu „Hello Fairy“**
(20 pramenů × 20 RGB LED, 2 × 2 m, např. *Smart LED curtain lights* z Action).
ESP32-S3 se k závěsu **nepřipojuje dráty**: mluví s jeho původním ovladačem přes Bluetooth LE
stejně jako aplikace Hello Fairy a posílá mu celé obrázky 20 × 20.
Data (adsb.fi, ČHMÚ, RainViewer, Open-Meteo), nastavení WiFi a webové rozhraní jsou převzaté
z projektu [LED_Matrix_Panel](https://github.com/petus/LED_Matrix_Panel).

## Změny oproti originálu

Tato verze ([rdone2018/ESP32_Fairy_Curtain](https://github.com/rdone2018/ESP32_Fairy_Curtain)) vychází z
[petus/ESP32_Fairy_Curtain](https://github.com/petus/ESP32_Fairy_Curtain). Přidává:

| Změna | Co dělá |
|-------|---------|
| **Přepínání závěsů** | Při více závěsech v dosahu ukáže karta **Závěs → Nalezené závěsy** všechny se signálem; **Hledat závěsy** prohledá okolí bez přerušení spojení, **Přepnout** převede ovládání na jiný závěs. V Serial Monitoru klávesy `s` (hledat) a `n` (další závěs). API `POST /api/curtain/scan` a `/api/curtain/select`. |
| **Mazání vánočních motivů** | Motivy z vánoční knihovny jde smazat (skryjí se, pixel art zůstává ve firmwaru). **Obnovit smazané motivy** je vrátí. Poslední zbývající motiv smazat nejde. |
| **Přímá úprava vánočních motivů** | „Upravit“ otevře vánoční motiv v editoru a „Uložit“ ho přepíše (bez kopie do Mých motivů). Upravené motivy mají ✎, tlačítko **Originál** vrátí původní obrázek. „PF <rok>“ se kreslí živě, upravit jde jen jeho kopie. |
| **Lite verze pro klasické ESP32** | Na klasickém ESP32 (např. ESP32-WROOM-32, 4 MB) se firmware sám přeloží jako lite: motivy, editor a hodiny (NTP), bez letadel, počasí a radaru – nic přes HTTPS, aby stačila RAM. Web tyto části skryje. Nastavení desky je v [Vlastním překladu](#vlastní-překlad-arduino-ide). |
| **Vlastní NTP server** | *Systém → Zařízení → NTP server*: název nebo IP adresa vlastního časového serveru (např. router v síti, kde je veřejné NTP blokované). Použije se hned po uložení; pool.ntp.org a time.google.com zůstávají jako záloha. Prázdné = jen veřejné servery. |
| **Formát data** | *Hodiny a počasí → Hodiny → Formát data*: datum pod časem jako 8.12, 8.12., 08.12, 08:12, 08/12, 12/08 (MM/DD) nebo 08-12. Rok se na 20 bodů nevejde. |
| **Vypnutí závěsu** | *Stav → Na závěsu → Vypnout závěs*: závěs se vypne v každém režimu, stejné tlačítko ho zase zapne (*Zapnout závěs*) a pošle obrázek znovu. Testovací obrázek a náhled z editoru se ukážou i při vypnutém závěsu. Neukládá se: po restartu je závěs zapnutý. API: `POST /api/power` `{"on": true\|false}`, stav v `/api/status` jako `off`. |
| **Hudební režim** | *Stav → Na závěsu → Hudba 1 / 2 / 3 / 4* (vedle *Vypnout závěs*): závěs přepne do vlastního hudebního režimu 1–4 (čtyři mikrofonní režimy oficiální aplikace) a reaguje na zvuk svým mikrofonem; automatické barvy, zesílení mikrofonu 1–100 posuvníkem *Systém → Hudební režim → Zesílení mikrofonu* (výchozí 80, projeví se po uložení, v `/api/config` jako `musicGain`), jas podle nastavení. Zvolené tlačítko svítí; jiné tlačítko přepne režim, nové kliknutí na zvolené hudební režim vypne a pošle obrázek znovu. Mezitím se obrázky neposílají. Funguje i s paralelním ovládáním. Neukládá se: po restartu je vypnutý. Příkaz `AA 03 09 03 …` podle [hello_fairy_ble](https://github.com/nzrutman/hello_fairy_ble) (PROTOCOL_CURTAIN.md). API: `POST /api/music` `{"mode": 0..4}` (0 = vypnout; `{"on": true}` = režim `FAIRY_MUSIC_MODE`), stav v `/api/status` jako `music` (číslo režimu, 0 = vypnuto). |
| **Paralelní ovládání více závěsů** | *Závěs → Nalezené závěsy → + Skupina* přidá závěs do skupiny (nejvýš 6), *− Skupina* nebo *Odebrat* v kartě **Paralelní ovládání** ho odebere. Dokud je ve skupině aspoň jeden závěs, ESP32 neudržuje trvalé spojení, ale obchází závěsy dokola: připojí se k prvnímu, pošle vypnutí/zapnutí, obrázek nebo jas (jen co se změnilo), odpojí se a pokračuje dalším. Všechny tak ukazují stejný obrázek, s odstupem asi 5–8 s na závěs. Přidání prvního závěsu do skupiny tam vloží i dosud ovládaný závěs. Nenalezené závěsy se hledají znovu každých 30 s, nedostupné dostanou čekání 2, 4 … 60 s. Karta ukazuje u každého stav (aktuální / čeká / chyba). Prázdná skupina = původní chování s jedním závěsem. API: `POST /api/curtain/group` `{"addr": "…", "add": true\|false}`, seznam v nastavení jako `fairyGroup`, stav v `/api/status` → `curtain.group`. |
| **Pohyb motivů** (z petus 0.1.5) | *Motivy*: pod každým motivem (i vlastním) jde vybrat pohyb – posun doleva / doprava / nahoru / dolů, blikání, třpyt, sněžení, postupné kreslení po řádcích – a rychlost. Posun a blikání dělá závěs sám (jeden krátký příkaz, obrázek se znovu nenahrává), ostatní posílá ESP32 krok za krokem. Funguje i s paralelním ovládáním, kreslené efekty jsou tam ale pomalé (každý krok = připojení ke každému závěsu). |
| **Výběr motivů** (z petus 0.1.5) | *Motivy → Přehrávání*: u každého vánočního i vlastního motivu zaškrtávátko, jestli se má promítat. Režim Motiv i střídání obrazovek procházejí jen zaškrtnuté; *Vybrat vše* / *Zrušit výběr*. Zaškrtnutí zapne střídání, *Zobrazit* ho vypne a nechá svítit jen jeden motiv. Nový vlastní motiv je vybraný hned. |
| **Rychlejší překreslování** (z petus 0.1.5) | *Závěs → Překreslování*: **nejrychlejší** posílá jen body, které se změnily (bez mazání; celý obrázek po připojení, zapnutí, pravidelném obnovení a po použití ovladače), **rychlé** smaže a pošle jen svítící body a pokračuje hned, jak závěs odpoví, **pomalé** je původní cesta jako oficiální aplikace (asi 3,2 s). Když se objeví chybné body, zvolte pomalejší. Když se spojení přeruší hned po rychlém nahrání, ESP32 samo přejde na pomalé. |
| **MQTT a Home Assistant** | *Systém → MQTT server*: připojení k MQTT serveru; zapnutí / vypnutí, hudební režimy, režimy obrazovky, závěsy, motivy a nastavení jdou ovládat a číst z domácí automatizace, v Home Assistantu se objeví samy. Topicy v části [MQTT](#mqtt). |

Hotové soubory v [Releases](https://github.com/petus/ESP32_Fairy_Curtain/releases) jsou z originálu a tyto změny
neobsahují: firmware je potřeba přeložit (viz [Vlastní překlad](#vlastní-překlad-arduino-ide)).

![Náhled obrazovek](docs/preview.png)

## Co zobrazuje

| Obrazovka | Na závěsu |
|-----------|-----------|
| Hodiny | HH:MM velkými číslicemi, pod nimi datum (volitelně, formát volitelný), barvy volitelné |
| Letadlo | ikona letadla natočená podle kurzu (sever nahoře), barva podle výšky: červená < 1 km, oranžová, žlutá, zelená, tyrkysová > 9 km |
| Počasí | ikona (slunce, měsíc, mraky, déšť, sníh, bouřka, mlha) a teplota barvou podle teploty |
| Radar | výřez 20 × 20 bodů kolem polohy (asi 120 × 120 km) v barvách ČHMÚ, bílý bod = poloha, růžová hranice republiky. ČHMÚ pro Českou republiku, RainViewer pro zbytek světa. **Jen na deskách s PSRAM.** |
| Motiv | vánoční motiv z knihovny (stromeček, hvězda, kometa, vločka, sněhulák, zvonek, adventní věnec, dárek, cukrová hůlka, baňka, perníček, cesmína, Santova čepice, kapr, PF s rokem) nebo vlastní z editoru; jeden vybraný, nebo zaškrtnuté po řadě, s pohybem nebo bez |
| Nastavení | modrá WiFi + „AP“ (nastavovací síť), žlutá (připojuji), zelená + „OK“ (připojeno) |

![Vánoční knihovna](docs/motifs.png)

**Editor motivů** (záložka Motivy): kreslení prstem nebo myší do mřížky 20 × 20, 9 barev + zhasnuto + vlastní odstín,
výplň plochy, kapátko, „Ukázat na závěsu“ (60 s) i živý náhled. Uložit jde až 16 vlastních motivů (flash, NVS),
upravit je nebo smazat. Vánoční motivy jde upravit přímo („Upravit“, pak „Uložit“): upravený obrázek se uloží
do flash, originál zůstává ve firmwaru a tlačítko „Originál“ ho vrátí („Uložit jako nový“ originál nechá a kopii
přidá do Mých motivů). „PF <rok>“ se kreslí za běhu, upravit jde jen jeho kopie.
Z vánoční knihovny jde motiv také smazat: jen se skryje (pixel art zůstává ve firmwaru) a tlačítko
„Obnovit smazané motivy“ ho vrátí. Poslední zbývající motiv smazat nejde.

Režimy obrazovek (automaticky / střídání / pevná obrazovka), noční režim, směr výhledu pro letadla
a ostatní nastavení fungují stejně jako u LED_Matrix_Panel.

**Omezení závěsu:** každý bod umí jen barvu (odstín), bílou nebo zhasnuto – jas jen pro celý obrázek.
Obrázky jdou přes Bluetooth, proto žádné vteřiny ani plynulé vlastní animace,
radar ukazuje jen nejnovější snímek.

## Deska a nahrání firmwaru

| Deska | Co funguje |
|---|---|
| [Seeed XIAO ESP32-S3](https://botland.cz/xiao/22878-seeed-xiao-esp32-s3-wifi-bluetooth-seeedstudio-113991114.html) (8 MB flash, 8 MB PSRAM), **doporučená** | všechno včetně radaru |
| Seeed XIAO ESP32-S3 Plus (16 MB flash, 8 MB PSRAM) | všechno včetně radaru |
| LaskaKit ESP32-S3-DEVKit (nemá PSRAM) | všechno kromě radaru (volba Radar je na webu zašedlá) |
| klasické ESP32, např. ESP32-WROOM-32 (4 MB flash) | **lite verze**: motivy, editor a hodiny; bez letadel, počasí a radaru |

Bluetooth zabere část vnitřní RAM, a radar proto potřebuje PSRAM. Klasické ESP32 nemá RAM na Bluetooth, WiFi a HTTPS
najednou, proto na něm běží jen lite verze (v Releases pro něj soubor není, je potřeba ji přeložit). ESP32-C3 nestačí.

1. Z [Releases](https://github.com/petus/ESP32_Fairy_Curtain/releases) stáhněte `.merged.bin` **pro svou desku**
   (`ESP32_Fairy_Curtain_XIAO-ESP32-S3.merged.bin`, `…_XIAO-ESP32-S3-Plus…`, `…_LaskaKit-ESP32-S3-DEVKit…`).
   Soubor pro jinou velikost flash nenaběhne.
2. Připojte desku: XIAO přes jeho USB-C, LaskaKit DEVKit přes USB-C označený **UART**.
3. Na [esp32flasher.chiptron.cz](https://esp32flasher.chiptron.cz/) soubor nahrajte od adresy 0x0, pak stiskněte RESET.
   Když se deska nepřipojí nebo nahrávání nezačne (častější u XIAO): držte **BOOT** (na XIAO „B“),
   krátce stiskněte **RESET** („R“) a pusťte BOOT.

## První spuštění

1. ESP32 vytvoří otevřenou WiFi **`ESP32-Fairy-Curtain-XXXX`**, závěs ukáže modrou WiFi a „AP“
   (závěs musí být zapnutý v zásuvce, telefon s aplikací Hello Fairy **odpojený**).
2. Připojte se telefonem, stránka se otevře sama (nebo `http://192.168.4.1`), na záložce **WiFi** zvolte domácí síť.
3. Závěs ukáže zelenou WiFi, stránka je pak na `http://esp32-fairy-curtain.local/`.
4. Na záložce **Závěs** pusťte **Testovací obrázek**: bílý řádek nahoře i dole, barvy zleva
   červená → fialová. Když je obrázek otočený nebo zrcadlený, opravte to v části **Montáž**.

První nalezený závěs s názvem „Hello Fairy-…“ se zapamatuje (adresa jde změnit nebo zapomenout).
Je-li v dosahu více závěsů, karta **Závěs → Nalezené závěsy** je všechny vypíše (**Hledat závěsy** hledá znovu bez přerušení spojení) a tlačítko **Přepnout** převede ovládání na jiný závěs jedním klikem. V Serial Monitoru: `s` hledá, `n` přepne na další závěs.
Závěs přijme jen jedno Bluetooth spojení: když chcete použít aplikaci, vypněte
**Ovládat závěs** – ESP32 spojení uvolní.

## Bluetooth a ošetření chyb

Spojení obsluhuje vlastní úloha (`fairy_ble.cpp`), web ani stahování dat nikdy nečekají na závěs.

| Situace | Co firmware udělá |
|---------|-------------------|
| závěs nenalezen (vypnutý, připojený telefon) | nové hledání s prodlevou 2, 4, 8 … 60 s |
| spojení spadne (odpojení, výpadek proudu, rušení) | zjistí se z odpojení, chyby zápisu nebo 3 nezodpovězených dotazů na stav (každých 20 s); znovu se připojí a pošle **celý** obrázek znovu |
| obrázek přerušený v půlce | nepovažuje se za zobrazený, po připojení se pošle celý |
| malé MTU (obrázek se nevejde do paketů) | chyba „MTU“, nic se neposílá, nový pokus |
| jiný model (ne 400 LED / 20 × 20) | varování na webu, posílá dál |
| závěs přepnutý ovladačem na jiný efekt | obrázek se znovu pošle po nastaveném čase (výchozí 15 min, 0 = nikdy) |
| noc „vypnout“ | povel vypnout, ráno zapnout a poslat obrázek |
| změna jasu | jen krátký povel, obrázek se znovu neposílá |

Stav, adresu, sílu signálu, firmware závěsu, počty obrázků a poslední chybu ukazuje záložka **Závěs**,
podrobný log Serial Monitor (115200 Bd, klávesy `h` nápověda, `t` test, `c` znovu připojit, `i` info).

WiFi musí mít zapnutý úsporný režim (modem sleep) – WiFi a Bluetooth sdílejí jedno rádio a ESP-IDF
s vypnutým spánkem a zapnutým Bluetooth spadne. Proto je ve `wifi_setup.cpp` `WiFi.setSleep(true)`.

## Vlastní překlad (Arduino IDE)

Ověřeno s těmito verzemi:

| Co | Verze |
|---|---|
| Arduino IDE | 2.x |
| [esp32 by Espressif Systems](https://github.com/espressif/arduino-esp32) (Boards Manager) | **3.3.10** |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) (h2zero) | **2.6.0** (musí být 2.x) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) (Benoit Blanchon) | **7.4.3** |
| [PNGdec](https://github.com/bitbank2/PNGdec) (Larry Bank) | **1.1.6** |

**`build_opt.h` musí zůstat ve složce sketche.** Arduino IDE ho předá překladu sketche i knihoven. Nastaví
buffer řádku PNGdec pro obrázek ČHMÚ široký 680 px (bez něj radar hlásí `PNG open error 7`) a menší Bluetooth stack.
Po změně `build_opt.h` smažte cache překladu, jinak se knihovny nepřeloží znovu.

Nastavení Arduino IDE v menu *Tools* (nejdřív vyberte desku, pak parametry pod ní):

| Položka v *Tools* | Seeed XIAO ESP32-S3 | Seeed XIAO ESP32-S3 Plus | LaskaKit ESP32-S3-DEVKit | Klasické ESP32 4 MB (lite), např. DOIT ESP32 DEVKIT V1 |
|---|---|---|---|---|
| Board | **ESP32S3 Dev Module** | **ESP32S3 Dev Module** | **ESP32S3 Dev Module** | **ESP32 Dev Module** |
| USB CDC On Boot | Disabled | Disabled | Disabled | – |
| CPU Frequency | 240MHz (WiFi) | 240MHz (WiFi) | 240MHz (WiFi) | 240MHz (WiFi/BT) |
| Flash Mode | QIO 80MHz | QIO 80MHz | QIO 80MHz | QIO, Flash Frequency 80MHz |
| Flash Size | **8MB (64Mb)** | **16MB (128Mb)** | **16MB (128Mb)** | **4MB (32Mb)** |
| Partition Scheme | **8M with spiffs (3MB APP/1.5MB SPIFFS)** | **16M Flash (3MB APP/9.9MB FATFS)** | **16M Flash (3MB APP/9.9MB FATFS)** | **Minimal SPIFFS (1.9MB APP with OTA/…)** |
| PSRAM | **OPI PSRAM** | **OPI PSRAM** | **Disabled** (deska PSRAM nemá) | Disabled |
| USB Mode | Hardware CDC and JTAG | Hardware CDC and JTAG | Hardware CDC and JTAG | – |
| Upload Mode | UART0 / Hardware CDC | UART0 / Hardware CDC | UART0 / Hardware CDC | – |
| Upload Speed | 921600 | 921600 | 921600 | 921600 |
| Arduino Runs On / Events Run On | Core 1 / Core 1 | Core 1 / Core 1 | Core 1 / Core 1 | Core 1 / Core 1 |
| Core Debug Level | None | None | None | None |
| Erase All Flash Before Sketch Upload | Disabled | Disabled | Disabled | Disabled |

Tučné hodnoty je nutné nastavit, ostatní jsou výchozí. *USB CDC On Boot* nechte **Disabled**, log jde na UART i na nativní USB.
Bez *OPI PSRAM* hlásí radar na XIAO, že deska nemá PSRAM. Velikost flash musí sedět s deskou:
firmware pro 16 MB na desce s 8 MB nenaběhne a dokola se restartuje (`Detected size(8192k) smaller than the size in the binary image header`).

**Klasické ESP32 (lite verze):** deska **DOIT ESP32 DEVKIT V1** nemá v Arduino IDE menu *Partition Scheme* (pevně 1,2 MB na program, firmware se nevejde:
`Sketch too big`), proto vyberte **ESP32 Dev Module**: stejný čip, stejné nahrávání. *Minimal SPIFFS* má dva sloty, aktualizace přes web funguje
(jádro 3.x ho jmenuje „…/190KB SPIFFS“, jádro 4.x „…/128KB SPIFFS“). Poprvé po změně rozdělení flash nahrajte přes USB. Lite verze se zapne sama
(`FAIRY_LITE` v `config.h`), knihovna PNGdec pro ni není potřeba. Na webu zmizí záložky Letadla a Radar, předpověď počasí
a obrazovky Letadlo, Radar a Předpověď; v záhlaví stránky je za datem sestavení „lite“. Čas jde jen z NTP (UDP port 123), vlastní server jde nastavit v *Systém → Zařízení*.
Na ESP32-S3 jde lite verzi vyzkoušet přidáním `-DFAIRY_LITE=1` do `build_opt.h`.

Aktualizace přes web: *Sketch → Export Compiled Binary*, pak na webu *Systém → Aktualizace firmwaru* soubor `.bin`.

## Vlastní motivy

Uložené motivy jsou v NVS (namespace `fcmotifs`, klíče `m0` až `m15`), každý jako blob
s názvem (max. 23 bajtů UTF-8) a 400 bajty barev řádek po řádku. Zabírají asi 7 kB.
Přežijí restart i aktualizaci firmwaru přes web (`.bin`). Nahrání `.merged.bin` od adresy 0x0 nebo erase flash je smaže spolu s nastavením.

Webové API (obrázek = 800 hex znaků, 400 bajtů barev řádek po řádku):

| Metoda | Adresa | Co dělá |
|--------|--------|---------|
| GET  | `/api/motifs` | seznam: `builtin` (bez smazaných), `user` (`on` = vybraný k promítání, `fx`, `speed` = pohyb), `userMax`, `hidden`, `chosen`, `cycle` |
| GET  | `/api/motif?id=N` | jeden motiv: `id`, `name`, `user`, `px` |
| POST | `/api/motif/save` | `{id?, name, px}`; bez `id` nový motiv, s `id` vánočního motivu ho upraví přímo; vrací `id` |
| POST | `/api/motif/reset` | `{id}`, upravený vánoční motiv zpět na originál |
| POST | `/api/motif/delete` | `{id}`; vlastní motiv se vymaže, vánoční skryje; ne poslední motiv |
| POST | `/api/motif/restore` | vrátí všechny smazané vánoční motivy, vrací `restored` |
| POST | `/api/motif/show` | `{id}`, přepne na obrazovku Motiv |
| POST | `/api/motif/select` | `{id, on}` nebo `{all}`, motivy vybrané k promítání (zapne střídání) |
| POST | `/api/motif/fx` | `{id, fx, speed}`, pohyb motivu: `fx` 0 žádný, 1 doleva, 2 doprava, 3 nahoru, 4 dolů, 5 blikání, 6 třpyt, 7 sněžení, 8 po řádcích; `speed` 0 až 2 |
| POST | `/api/motif/preview` | `{px}`, obrázek na 60 s (náhled z editoru) |

Id 0 až 14 jsou vánoční motivy (14 = PF s rokem), id 100 až 115 vlastní.
Smazané vánoční motivy jsou bitová maska pod klíčem `hidden` ve stejném namespace, upravené bloby `b0` až `b13`.

## Protokol

Paket `AA cmd délka data… součet`. Obrázek = `D0(03) D0(00)`, 6× `DA` (79 bodů po
`indexH indexL barva`, index = x · 20 + y), pauza 1,2 s, `D0(04) D0(01)`. Barva 0–180 = odstín / 2,
254 zhasnuto, 255 bílá. Protokol rozluštil projekt
[nzrutman/hello_fairy_ble](https://github.com/nzrutman/hello_fairy_ble) (PROTOCOL_CURTAIN.md).

Pohyb: první bajt `D0(01)` je směr: 0 stojí, 5 bliká, 7 až 10 dokola nahoru / dolů / doleva / doprava,
třetí bajt rychlost 0 až 100. Obrázek se kvůli tomu znovu nenahrává.

Rychlost překreslování (záložka Závěs): **nejrychlejší** jen změněné body bez mazání, **rychlé** smazat a poslat
jen svítící body, **pomalé** všech 400 bodů s pauzami oficiální aplikace (asi 3,2 s). První dvě pokračují hned,
jak závěs odpoví, pauza aplikace je jen časový limit. Paket nemá nikdy víc než 79 bodů (242 B).

## MQTT

*Systém → MQTT server*: adresa, port, jméno klienta, uživatel MQTT, heslo, topic a úplný topic. Bez adresy je MQTT vypnuté.
Názvy jsou jako u Tasmoty: `%prefix%` v úplném topicu se nahradí `cmnd`, `stat` nebo `tele`, `%topic%` topicem.

| Topic (úplný topic `%prefix%/%topic%/`) | Obsah |
|---|---|
| `cmnd/<topic>/<příkaz>` | příkazy, na velikosti písmen nezáleží |
| `stat/<topic>/STATE` | vypínače, režimy a nastavení jako JSON, retained, po každé změně (i z webu) |
| `stat/<topic>/RESULT` | odpověď na příkaz: `{"command": "brightDay", "result": "ok"}` nebo důvod, proč ne |
| `tele/<topic>/SENSOR` | aktuální obrazovka, spojení se závěsem, nalezené závěsy, letadlo, déšť a předpověď jako JSON, po změně a každou minutu |
| `tele/<topic>/LWT` | `Online` / `Offline`, retained |

| Záložka | Příkazy |
|---|---|
| Stav | `power` ON / OFF / TOGGLE, `music` 0–4 (0 = vypnuto), `mode` Automatic / Rotation / Clock / Aircraft / Radar / Forecast / Motif |
| Závěs | `curtainScan`, `curtainConnect` [adresa], `curtainRemove` [adresa], `curtainAdd` adresa (paralelní ovládání), `fairyRot` 0 / 90 / 180 / 270, `fairyFlipH`, `fairyFlipV` |
| Motivy | `motifCycle` (Go through the selected motifs / One motif), `motifCycleS`, `motif` číslo |
| Poloha | `place`, `lat`, `lon` |
| Letadla | `planeOn`, `planeRadius`, `planeMinAlt`, `planeCallsign`, `planePeriod`, `planeMinShow`, `planeColAlt`, `planeCol`, `viewOn`, `viewDir`, `viewHalf`, `viewRange` |
| Radar | `radarOn`, `radarSrc` (CHMI / RainViewer), `rainRadius`, `rainDbz`, `radarBorder` |
| Hodiny a počasí | `clockCol`, `clockDate`, `dateFmt`, `dateCol`, `fcOn`, `fcEvery`, `fcShow` |
| Displej | `autoPlane`, `autoPlaneShow`, `autoPlaneEvery`, `rotClock`, `rotForecast`, `rotRadar`, `rotRadarDry`, `rotPlane`, `rotMotif`, `rotS`, `brightDay`, `brightNight`, `nightMode` (Off / Time range / Sunset to sunrise), `nightStart`, `nightEnd`, `nightAction`, `nightClockOnly` |
| Systém | `musicGain` 1–100 |

Příklad: `cmnd/fairy_curtain_1A2B/brightDay` se zprávou `40`. Vypínače berou ON / OFF / TOGGLE, výběry text nebo
číslo z `/api/config`. Příkazy poslané s příznakem retain se ignorují (spustily by se po každém novém připojení).

`curtainConnect` s adresou přepne na daný závěs, bez adresy se znovu připojí k zapamatovanému.
`curtainRemove` závěs zapomene a vyřadí ho z paralelního ovládání; další hledání pak připojí první nalezený závěs,
takže když je v dosahu jen jeden, je to zase ten samý.

**Home Assistant**: se zaškrtnutou volbou *Home Assistant* se zařízení a vše výše objeví samo (MQTT discovery, prefix
`homeassistant`): vypínače, tlačítka, výběry, čísla a senzory. Odškrtnutí je zase odebere.

Spojení není šifrované (bez TLS), je určené pro server v domácí síti. Heslo je uložené jen v ESP32: stránka ho neukazuje
a není ani v záloze nastavení. Verze lite nemá letadla, radar a předpověď, deska bez PSRAM radar. Není potřeba žádná další
knihovna, MQTT klient je součástí jádra ESP32.

## Struktura projektu

```
ESP32_Fairy_Curtain.ino   setup() / loop()
build_opt.h         přepínače překladu pro PNGdec a NimBLE (nemazat)
config.h            rozměry závěsu, barvy, časování Bluetooth, výchozí hodnoty
fairy_ble.h/.cpp    Bluetooth spojení se závěsem (vlastní úloha, reconnect, keep-alive)
frame.h/.cpp        obrázek 20×20, barvy, písma 3×5 a 3×7, otočení/zrcadlení
screens.h/.cpp      hodiny, letadlo, počasí, radar, obrázky nastavení a test
effects.h/.cpp      pohyb motivů (třpyt, sněžení, po řádcích)
motifs.h/.cpp       vánoční knihovna (pixel art) a vlastní motivy v NVS
station.h/.cpp      která obrazovka, noční režim, jas, napájení závěsu
mqtt_bridge.h/.cpp  MQTT klient, příkazy, stavy, Home Assistant discovery
settings, wifi_setup, web, web_page, fetcher, net, time_sync, sun, adsb,
forecast, chmu, rainviewer, png_stream, radar_*  převzato z LED_Matrix_Panel
```

Autor: [chiptron.cz](https://chiptron.cz)

**Česky** | [English](README_EN.md)
