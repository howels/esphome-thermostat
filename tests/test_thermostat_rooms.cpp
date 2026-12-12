// g++ -std=c++17 -I esphome -x c++ tests/test_thermostat_rooms.cpp -o /tmp/test_thermostat_rooms && /tmp/test_thermostat_rooms
#include "thermostat_rooms.h"

#include <cassert>
#include <iostream>
#include <string>

int main() {
  ThermostatRooms rooms;
  assert(rooms.parse(
      "v1;bed|Bedroom|19.4|19.0|idle|bed|Heating|heat||*a~Heating,b~Away", 1));
  assert(rooms.room[0].control_line() == "Schedule · Heating");
  assert(std::string(rooms.room[0].schedule_button_label(0)) == "1");
  assert(std::string(rooms.room[0].schedule_button_label(1)) == "2");
  assert(std::string(rooms.room[0].mode_effect()) == "Until next schedule");
  assert(rooms.room[0].mode_icon()[0] != '\0');

  assert(rooms.parse(
      "v1;bed|Bedroom|19.4|19.0|idle|bed||heat|1|*a~Heating,+2", 2));
  assert(rooms.room[0].hold);
  assert(rooms.room[0].schedule.empty());
  assert(rooms.room[0].schedule_count == 1);
  assert(rooms.room[0].schedules_omitted == 2);
  assert(rooms.room[0].control_line() == "Manual · Held");
  assert(std::string(rooms.room[0].mode_effect()) == "Until next schedule");

  assert(rooms.parse("v1;bed|Study|20|21|idle|||off||", 3));
  assert(std::string(rooms.room[0].mode_effect()) == "Sets house mode");
  assert(std::string(rooms.button_label(0)) == "S");
  assert(std::string(rooms.room[0].mode_icon()) != std::string("\U000F0238") ||
         rooms.room[0].mode == "heat");

  assert(rooms.parse("v1;x|Étage|20|21|idle||||", 4));
  assert(std::string(rooms.button_label(0)) == "?");
  assert(rooms.parse("v1;x|kitchen|20|21|idle||||", 5));
  assert(std::string(rooms.button_label(0)) == "K");

  assert(rooms.parse("v1;bed|Bedroom|19|20|idle|bed|Weekday", 6));
  assert(rooms.room[0].schedule == "Weekday");
  assert(rooms.room[0].mode.empty());
  assert(rooms.room[0].schedule_count == 0);
  assert(rooms.room[0].schedules_omitted == 0);

  std::cout << "ok\n";
  return 0;
}
