#pragma once
// Room list pushed by Home Assistant (blueprints/thermostat_rooms.yaml)
// through the set_rooms API action.
//
// Format: "v1;" followed by records separated by ';'.
// Record: area_id|name|temperature|target|action|icon|schedule|mode|hold|schedules
// The last three fields are optional. A 7-field record is manual mode with no schedule list.
// Empty temperature or target means unknown. Action is heating, cooling, off or idle.
// Icon is an optional key mapped to a Material Design Icons glyph; empty uses the room initial.
// Schedule is the friendly name of the schedule currently in effect; empty means manual control.
// Mode is off, heat, cool or heat_cool. Hold is 1 while a manual override suspends a schedule.
// Schedules is a comma-separated list of id~name, with * before the id of the active schedule.
// A trailing +N counts schedules that did not fit on the ring.
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "thermostat_num.h"

struct RoomScheduleSlot {
  std::string id;
  std::string name;
  bool active{false};
};

struct ThermostatRoom {
  static constexpr int MAX_SCHEDULES = 6;
  std::string id;
  std::string name;
  std::string action;
  std::string icon;
  std::string schedule;
  std::string mode;
  RoomScheduleSlot schedules[MAX_SCHEDULES];
  int schedule_count{0};
  int schedules_omitted{0};
  bool hold{false};
  float temp{NAN};
  float target{NAN};

  // "Schedule · Name", "Manual · Held", or "Manual".
  std::string control_line() const {
    if (!schedule.empty())
      return std::string("Schedule · ") + schedule;
    if (hold)
      return "Manual · Held";
    return "Manual";
  }

  static const char *action_word(const std::string &action) {
    if (action == "heating") return "Heating";
    if (action == "cooling") return "Cooling";
    if (action == "off") return "Off";
    if (action.empty()) return "";
    return "Idle";
  }

  static const char *action_short(const std::string &action) {
    if (action == "heating") return "Heat";
    if (action == "cooling") return "Cool";
    if (action == "off") return "Off";
    return "Idle";
  }

  const char *mode_word() const {
    if (mode == "off") return "Off";
    if (mode == "heat") return "Heat";
    if (mode == "cool") return "Cool";
    if (mode == "heat_cool") return "Heat or cool";
    return "--";
  }

  const char *mode_icon() const {
    if (mode == "off") return "\U000F0425";
    if (mode == "heat") return "\U000F0238";
    if (mode == "cool") return "\U000F0717";
    if (mode == "heat_cool") return "\U000F1A79";
    return "\U000F050F";
  }

  // A mode change holds until the next schedule entry when a schedule owns the
  // room. Otherwise the room climate copies the mode onto the central climate.
  const char *mode_effect() const {
    if (hold || !schedule.empty())
      return "Until next schedule";
    for (int i = 0; i < schedule_count; i++)
      if (schedules[i].active)
        return "Until next schedule";
    return "Sets house mode";
  }

  uint32_t mode_color() const {
    if (mode == "off") return 0xFFFFFF;
    if (mode == "cool") return 0x2196F3;
    if (mode == "heat_cool") return 0xFFC107;
    if (mode == "heat") return 0xFF5722;
    return 0xFFFFFF;
  }

  uint32_t control_color() const {
    return schedule.empty() ? 0x90A4AE : 0xFFC107;
  }

  // Slot number. Initials collide, and the button font has no non-ASCII letters.
  const char *schedule_button_label(int idx) const {
    static const char *const labels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};
    if (idx < 0 || idx >= schedule_count || idx > 8)
      return "";
    return labels[idx];
  }

  // Colour of one mode button. The selected mode keeps its hue. The others are grey.
  uint32_t mode_button_color(const char *want) const {
    if (mode == want)
      return mode_color();
    return 0x455A64;
  }

  uint32_t schedule_color(int idx) const {
    if (idx < 0 || idx >= schedule_count || !schedules[idx].active)
      return 0xFFFFFF;
    return schedule.empty() ? 0x90A4AE : 0xFFC107;
  }
};

struct ThermostatRooms {
  static constexpr int MAX = 6;
  static constexpr size_t MAX_TEXT = 40;
  ThermostatRoom room[MAX];
  int count{0};
  uint32_t stamp{0};  // millis() of the last successful parse
  bool last_parse_ok{true};
  std::string last_error;

  static float to_float(const std::string &s) { return thermostat_to_float(s); }

  // ASCII letter or digit from the button font. Anything else is "?".
  static const char *initial_glyph(const std::string &name) {
    static const char *const letters[] = {
        "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
        "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"};
    static const char *const digits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
    if (name.empty())
      return "";
    unsigned char c = (unsigned char) name[0];
    if (c < 0x80) {
      char u = (char) toupper(c);
      if (u >= 'A' && u <= 'Z')
        return letters[u - 'A'];
      if (u >= '0' && u <= '9')
        return digits[u - '0'];
    }
    return "?";
  }

  static std::string sanitize_field(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
      if (c == '|' || c == ';')
        out.push_back(' ');
      else
        out.push_back(c);
    }
    while (!out.empty() && out.back() == ' ')
      out.pop_back();
    if (out.size() > MAX_TEXT) {
      out.resize(MAX_TEXT - 3);
      out += "...";
    }
    return out;
  }

  const char *status_text() const {
    if (!last_parse_ok && !last_error.empty())
      return last_error.c_str();
    if (!last_parse_ok)
      return "parse error";
    return "ok";
  }

  // Material Design Icons glyph for a room icon key, or "" for initial-letter fallback.
  static const char *icon_for(const std::string &k) {
    if (k == "bed") return "\U000F02E3";
    if (k == "sofa") return "\U000F04B9";
    if (k == "stove") return "\U000F04DE";
    if (k == "silverware") return "\U000F0A70";
    if (k == "desk") return "\U000F1239";
    if (k == "shower") return "\U000F09A0";
    if (k == "table_chair") return "\U000F1061";
    if (k == "home") return "\U000F02DC";
    if (k == "stairs") return "\U000F04CD";
    if (k == "washing") return "\U000F072A";
    if (k == "garage") return "\U000F06D9";
    if (k == "baby") return "\U000F068F";
    if (k == "radiator") return "\U000F0438";
    if (k == "thermometer") return "\U000F050F";
    return "";
  }

  // id~name entries, comma-separated. A leading * marks the active schedule.
  // Names are capped per slot. The whole field is not passed through sanitize_field,
  // which would cut a six-schedule list down to 40 characters.
  static void parse_schedules(const std::string &field, ThermostatRoom &room) {
    room.schedule_count = 0;
    room.schedules_omitted = 0;
    size_t pos = 0;
    while (pos < field.size() && room.schedule_count < ThermostatRoom::MAX_SCHEDULES) {
      size_t comma = field.find(',', pos);
      if (comma == std::string::npos)
        comma = field.size();
      std::string item = field.substr(pos, comma - pos);
      pos = comma + 1;
      if (item.empty())
        continue;
      if (item[0] == '+') {
        char *end = nullptr;
        long extra = strtol(item.c_str() + 1, &end, 10);
        if (end != item.c_str() + 1 && extra > 0)
          room.schedules_omitted += (int) extra;
        continue;
      }
      bool active = false;
      if (item[0] == '*') {
        active = true;
        item.erase(0, 1);
      }
      size_t tilde = item.find('~');
      std::string id;
      std::string name;
      if (tilde == std::string::npos) {
        id = item;
        name = item;
      } else {
        id = item.substr(0, tilde);
        name = item.substr(tilde + 1);
      }
      id = sanitize_field(id);
      name = sanitize_field(name);
      if (id.empty())
        continue;
      RoomScheduleSlot &slot = room.schedules[room.schedule_count++];
      slot.id = id;
      slot.name = name.empty() ? id : name;
      slot.active = active;
    }
  }

  // Replaces the room list on a valid v1 payload.
  // On a bad version prefix, keeps the previous rooms and sets last_error.
  bool parse(const std::string &s, uint32_t now_ms) {
    if (s.compare(0, 3, "v1;") != 0) {
      last_parse_ok = false;
      last_error = "set_rooms: expected v1; prefix (kept previous rooms)";
      return false;
    }
    // Static: each room holds schedule strings, and six of them overflow a small loop stack.
    static ThermostatRoom next[MAX];
    int next_count = 0;
    int skipped = 0;
    size_t pos = 3;
    while (pos <= s.size() && next_count < MAX) {
      size_t end = s.find(';', pos);
      if (end == std::string::npos)
        end = s.size();
      std::string rec = s.substr(pos, end - pos);
      pos = end + 1;
      if (rec.empty())
        continue;
      std::string f[10];
      size_t start = 0;
      int n = 0;
      while (n < 10) {
        size_t bar = rec.find('|', start);
        if (bar == std::string::npos) {
          f[n++] = rec.substr(start);
          break;
        }
        f[n++] = rec.substr(start, bar - start);
        start = bar + 1;
      }
      if (n < 5 || f[0].empty()) {
        skipped++;
        continue;
      }
      ThermostatRoom &r = next[next_count++];
      r = ThermostatRoom{};
      r.id = sanitize_field(f[0]);
      r.name = sanitize_field(f[1]);
      r.temp = to_float(f[2]);
      r.target = to_float(f[3]);
      r.action = sanitize_field(f[4]);
      r.icon = (n >= 6) ? sanitize_field(f[5]) : "";
      r.schedule = (n >= 7) ? sanitize_field(f[6]) : "";
      r.mode = "";
      if (n >= 8) {
        const std::string mode = sanitize_field(f[7]);
        if (mode == "off" || mode == "heat" || mode == "cool" || mode == "heat_cool")
          r.mode = mode;
      }
      r.hold = (n >= 9 && sanitize_field(f[8]) == "1");
      r.schedule_count = 0;
      if (n >= 10)
        parse_schedules(f[9], r);
    }
    for (int i = 0; i < next_count; i++)
      room[i] = next[i];
    count = next_count;
    stamp = now_ms;
    last_parse_ok = true;
    if (skipped > 0) {
      char buf[48];
      snprintf(buf, sizeof(buf), "set_rooms: skipped %d bad record(s)", skipped);
      last_error = buf;
    } else {
      last_error.clear();
    }
    return true;
  }

  // Clears the list if nothing has arrived for max_age_ms. Returns true if it cleared.
  bool expire(uint32_t now_ms, uint32_t max_age_ms) {
    if (count > 0 && (uint32_t) (now_ms - stamp) > max_age_ms) {
      for (int i = 0; i < count; i++)
        room[i] = ThermostatRoom{};
      count = 0;
      return true;
    }
    return false;
  }

  // 1-based index of the room with this id, or 0.
  int find(const std::string &id) const {
    for (int i = 0; i < count; i++)
      if (room[i].id == id)
        return i + 1;
    return 0;
  }

  int heating() const {
    int n = 0;
    for (int i = 0; i < count; i++)
      if (room[i].action == "heating")
        n++;
    return n;
  }

  // Glyph colour. Heating and cooling keep their colour. Off and idle stay light;
  // the button disc (grey, or none) carries that difference.
  static uint32_t color_for(const std::string &action) {
    if (action == "heating") return 0xFF9800;
    if (action == "cooling") return 0x2196F3;
    return 0xECEFF1;
  }

  // Disc behind a room glyph. 0 means no disc. Off is opaque grey; heat and cool are tinted.
  static uint32_t disc_fill(const std::string &action) {
    if (action == "heating") return 0xFF9800;
    if (action == "cooling") return 0x2196F3;
    if (action == "off") return 0x78909C;
    return 0;
  }

  static int disc_opa(const std::string &action) {
    if (action == "off") return 255;
    if (action == "heating" || action == "cooling") return 0x55;
    return 0;
  }

  // Dial chip: 20% action colour, glyph in that colour, grey-blue when off.
  static void chip_colors(const std::string &action, uint32_t &bg, uint32_t &fg) {
    bg = 0xFFFFFF;
    fg = 0xFFFFFF;
    if (action == "heating") {
      bg = fg = 0xFF9800;
    } else if (action == "cooling") {
      bg = fg = 0x2196F3;
    } else if (action == "off") {
      bg = 0x455A64;
      fg = 0xB0BEC5;
    }
  }

  // Glyph for a room button (0-based index): configured icon, or uppercase initial letter.
  const char *button_label(int idx) const {
    if (idx < 0 || idx >= count)
      return "";
    const char *g = icon_for(room[idx].icon);
    if (g[0])
      return g;
    if (!room[idx].name.empty())
      return initial_glyph(room[idx].name);
    return "";
  }

  std::string summary() const {
    std::string out;
    for (int i = 0; i < count; i++) {
      if (i)
        out += ", ";
      out += room[i].name;
    }
    return out.empty() ? "none" : out;
  }
};

inline ThermostatRooms thermostat_rooms;
