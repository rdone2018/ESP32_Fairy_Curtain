/**
 * @file    mqtt_bridge.h
 * @brief   MQTT client: control the curtain and read its state from a home
 *          automation system (Home Assistant, Node-RED, openHAB...).
 *
 * The server and the topics are set on the System tab (Settings::Mqtt, empty
 * host = off). Topics follow Tasmota: the "full topic" %prefix%/%topic%/ gives
 *
 *   cmnd/<topic>/<command>   commands (case does not matter)
 *   stat/<topic>/STATE       switches, modes and settings, JSON, retained,
 *                            sent after every change
 *   stat/<topic>/RESULT      answer to a command {command, result}
 *   tele/<topic>/SENSOR      screen, curtains found, aircraft, rain, forecast, JSON
 *   tele/<topic>/LWT         Online / Offline, retained
 *
 * The commands are the "id" column of the table in mqtt_bridge.cpp:
 *   power ON|OFF|TOGGLE, music 0..4, mode Automatic|Rotation|Clock|...,
 *   motif <id>, curtainScan, curtainConnect [address], curtainAdd <address>,
 *   curtainRemove [address] and the settings by their /api/config key
 *   (brightDay 60, nightMode Off, lat 50.08...).
 * Commands with the retain flag are ignored: they would run again after every
 * reconnect.
 *
 * With discovery on, every row of the table also shows up in Home Assistant.
 *
 * The esp_mqtt client of the ESP32 core has its own task and reconnects by
 * itself. Its callback only puts commands into a queue; everything else runs
 * in the loop task, because Settings changes, Motifs and Station do too.
 * No TLS: meant for a server in the home network.
 */
#pragma once

#include <ArduinoJson.h>

namespace Mqtt {

  void begin();

  /// Call from loop(): connects when the home WiFi is up, runs commands,
  /// publishes changes.
  void loop();

  /// The connection settings changed: disconnect and connect again.
  void restart();

  /// For the web page: {on, connected, error?}, error = unreachable, login,
  /// client, refused, memory
  void statusJson(JsonObject out);

}  // namespace Mqtt
