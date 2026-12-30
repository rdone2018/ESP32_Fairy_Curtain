/**
 * @file    web.h
 * @brief   Web server: settings page + JSON API + firmware update.
 *
 *   GET  /                 settings page (web_page.h)
 *   GET  /api/status       time, screen, WiFi, curtain, aircraft, radar, memory, picture
 *   GET  /api/config       all settings
 *   POST /api/config       change settings (JSON, only the keys sent); MQTT server: mqttHost,
 *                          mqttPort, mqttClient, mqttUser, mqttPass (never sent back,
 *                          mqttPassSet instead), mqttTopic, mqttFull, mqttHa
 *   GET  /api/scan         WiFi networks around ({done:false} while scanning)
 *   POST /api/wifi         {ssid, pass} – connect to a home network
 *   POST /api/wifi/forget  forget the home network -> access point
 *   POST /api/mode         {mode: AUTO|CLOCK|PLANE|RADAR|FORECAST|ROTATE|MOTIF}
 *   POST /api/curtain/test       colour test picture for 15 s
 *   GET  /api/motifs             motif list {builtin:[{id,name,on,fx,speed}], user:[…], active, chosen, cycle}
 *                                on = selected for the playback, fx / speed = movement (effects.h)
 *   GET  /api/motif?id=N         one motif {id, name, user, edited, editable, px: 800 hex chars}
 *   POST /api/motif/save         {id?, name, px} -> {id}; without id a new user motif,
 *                                with a Christmas motif's id that motif is edited in place
 *   POST /api/motif/reset        {id} – edited Christmas motif back to the original
 *   POST /api/motif/delete       {id} – user motif erased, built-in one hidden (not the last motif)
 *   POST /api/motif/restore      bring back all deleted built-in motifs -> {restored}
 *   POST /api/motif/show         {id} -> motif screen with that motif
 *   POST /api/motif/select       {id, on} or {all} – motifs selected for the playback (switches it on)
 *   POST /api/motif/fx           {id, fx, speed} – movement: fx 0 none, 1 left, 2 right, 3 up,
 *                                4 down, 5 blinking, 6 twinkle, 7 snowfall, 8 line by line; speed 0..2
 *   POST /api/motif/preview      {px} -> editor picture on the curtain for 60 s
 *   POST /api/curtain/reconnect  close the Bluetooth link and connect again
 *   POST /api/curtain/forget     forget the remembered curtain (take the first one found)
 *   POST /api/curtain/scan       look for curtains now (link stays up), list in status "seen"
 *   POST /api/curtain/select     {addr} – switch to that curtain (remembered) and connect
 *   POST /api/curtain/group      {addr, add} – add / remove a curtain for parallel control
 *   GET  /api/export       settings as a downloadable file
 *   POST /api/import       settings from such a file
 *   POST /api/reboot       restart
 *   POST /api/reset        factory reset (settings + WiFi) and restart
 *   POST /update           firmware .bin (multipart upload)
 *
 * In access-point mode every unknown address is redirected to the page,
 * so phones open it automatically after joining the network.
 * Runs in the main loop (Web::loop()).
 */
#pragma once

#include <ArduinoJson.h>

namespace Web {

  void begin();
  void loop();

  /// Change settings (keys as in /api/config, without the MQTT ones) and react
  /// to them: new radar download, clock, curtain... Loop task only. Also used
  /// for MQTT commands.
  void applyConfig(JsonObjectConst json);

}  // namespace Web
