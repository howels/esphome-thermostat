# esphome-thermostat

ESPHome LVGL firmware and a single Home Assistant automation blueprint for a 480×480 rotary display acting as a central and multi-room thermostat. Two panels are supported. The WT32S3-21S (ZX2D10GE01R-V4848) and the Elecrow CrowPanel 2.1 inch rotary display are both 480×480, so the menu geometry is the same on both.

## Architecture

- **Shared UI** (`esphome/thermostat-common.yaml`): LVGL pages, backlight timeout with 5 s fade-out, and the Home Assistant contract. It publishes `Node name` (`App.get_name()`) and registers as project `howels.thermostat`. Room lists and outdoor weather arrive over `esphome.<node>_set_rooms` and `esphome.<node>_set_weather`. The `set_rooms` contract is documented in [`contract/set-rooms-v1.md`](contract/set-rooms-v1.md) (`v1;` then `area_id|name|temperature|target|action|icon|schedule|mode|hold|schedules`). A bad payload keeps the previous room list and logs an error; the dial may show `(stale)`. Dial changes fire `esphome.thermostat_room_set`, `esphome.thermostat_room_mode`, `esphome.thermostat_room_schedule`, and `esphome.thermostat_rooms_request` with the node name in the event data. Daily room schedules are authored in Home Assistant ([Abstract Thermostats](https://github.com/howels/ha-abstract-thermostats)). The dial shows whether a room is under Manual or Schedule control and can select the room mode or an active schedule. `esphome.project.version` lives in this file.
- **WT32S3-21S hardware** (`esphome/thermostat-wt32s3-21s-base.yaml`): ST7701S panel, rotary encoder, centre button, backlight, RGB ring and vibration motor.
- **Elecrow CrowPanel 2.1 hardware** (`esphome/thermostat-elecrow-21-base.yaml`): ST7701S panel on the RGB bus, brought up through the PCF8574 expander, rotary encoder and centre button. A touch on the panel wakes the backlight. The published pinout has no addressable RGB ring and no vibration motor, so those outputs are unused. The knob and the centre press operate the same menus as the WT32S3-21S.
- **Local device file** (`esphome/thermostat-example.yaml` or `esphome/thermostat-elecrow-21-example.yaml`): holds only per-device substitutions, Wi-Fi credentials, fallback AP details and the API encryption key, then includes the matching hardware package.
- **Home Assistant blueprint** (`blueprints/thermostat_rooms.yaml`): one automation per thermostat. Each automation selects its device and resolves that device's Room targets entity and action names on every run. It coordinates central heating, radiator valves (TRVs) and air conditioning for the areas configured in that automation.

## UI overview

- **Main dial**: target temperature roller, central mode colour, current temperature, and a condensed 1- or 2-line room summary showing each room's icon (or initial) and rounded temperature. When the heating is off, the main dial displays outdoor weather, daily high/low/rain, feels-like temperature, humidity, and wind.
- **Main hub** (short click from main dial): 8-slot ring with Back, Mode, and up to 6 rooms. Focused items appear in the centre. On Back, the centre displays the day/time and outdoor weather. A focused room shows its name, current temperature, `Schedule · name` or `Manual`, and the setpoint. Room buttons show each room's configured icon (or initial) coloured by action: orange for heating, blue for cooling, grey for off, white for idle.
- **House mode menu**: single ring selecting `Off`, `Heat only`, `Cool only`, or `Heat or cool` for the central climate.
- **Room temperature page**: one click on a room in the main hub. Rotate to adjust that room's target (debounced by 700 ms). The page states `Schedule · name`, `Manual`, or `Manual · Held`, plus the current action. A second click opens the room hub. Long press returns to the main dial.
- **Room hub**: amber ring and a `Room menu` title, distinct from the main hub. Back returns to the main hub. The other buttons open the temperature page, the room mode ring, or the room schedule ring. Long press returns to the main dial.
- **Room mode and schedule rings**: Off, Heat, Cool, or Heat/Cool. With a schedule active this holds until the next entry. With no schedule it sets the house mode, and the page says so. Clear schedule removes the active schedule. Choosing the schedule that is already active clears a hold and resumes it. The ring shows at most six schedules, numbered, and says when more exist.
- **Backlight timeout**: exposed as a `Backlight timeout` configuration number entity in Home Assistant (0–3600 s, 0 disables). When the timer expires, the backlight fades out over 5 s. On the WT32S3-21S the RGB ring fades with it. A press or a rotation wakes the display without activating a widget. On the CrowPanel a touch does the same.

## Installation

### 1. ESPHome

1. Copy the contents of `esphome/` into your ESPHome `config/` directory.
2. For a WT32S3-21S, copy `thermostat-example.yaml` to `thermostat-wt32s3-21s.yaml`. For an Elecrow CrowPanel 2.1, copy `thermostat-elecrow-21-example.yaml` to `thermostat-elecrow-21.yaml`. Fill in the substitutions and `!secret` entries.
3. Compile and upload with ESPHome 2026.11 or newer:
   ```bash
   esphome run thermostat-wt32s3-21s.yaml
   ```
   or `esphome run thermostat-elecrow-21.yaml`.
4. In Home Assistant, open Settings > Devices & services > ESPHome, choose Configure on the thermostat entry, and enable **Allow the device to perform Home Assistant actions**.

### 2. Home Assistant blueprint

1. Copy `blueprints/thermostat_rooms.yaml` to `/config/blueprints/automation/esphome-thermostat/thermostat_rooms.yaml`, or import it from this repository URL.
2. Reload automations (Settings > Automations & scenes > three-dot menu > Reload automations).
3. Create one automation from **Thermostat rooms controller** for each thermostat:
   - Select that thermostat under **Thermostat**. The device appears after the firmware that publishes project `howels.thermostat` and the Node name sensor has been flashed.
   - Configure up to six rooms in **Room 1** through **Room 6** (area, icon, optional external temperature sensor, optional radiator valves and air conditioning entities, and heating/cooling max offsets). Leave unused room areas empty. Leave the valve and AC selectors empty to auto-select from the area; with [Abstract Thermostats](https://github.com/howels/ha-abstract-thermostats) installed, those selectors are filled and saved on the next run so you can edit them as overrides.
   - Select the **Central heating thermostat** and an optional **Exclusion label**. Room targets are taken from the `Room targets` text entity on the selected device.
   - Configure valve capping, central target raising, and AC assist options.
   - Select your **Weather entity** and optional outdoor temperature, humidity, and feels-like sensor overrides.

## External sensor offset compensation

Each room accepts an optional external temperature sensor (otherwise the blueprint uses the median of temperature sensors in that area) plus separate heating and cooling maximum offsets.

- **Heating (TRVs and AC in heat mode)**: when the external sensor is below the requested target `T` and `0 < (unit_temp - external_temp) <= heat_max_offset`, the unit setpoint is raised by `unit_temp - external_temp` so it continues heating until the external sensor reaches `T`. If the gap exceeds `heat_max_offset`, no boost is applied.
- **Cooling (AC in cool mode)**: when the external sensor is above `T` and `0 < (external_temp - unit_temp) <= cool_max_offset`, the unit setpoint is lowered by `external_temp - unit_temp` so it continues cooling until the external sensor reaches `T`. If the gap exceeds `cool_max_offset`, no extra cooling offset is applied.

Requested room targets are stored in the selected thermostat's `Room targets` text entity, found from the device on every run, so periodic one-minute re-evaluation adjusts units without runaway. Readings outside 0–45 °C or gaps larger than the configured maximum offset are ignored, and the final setpoint is always clamped to `requested ± max_offset` and the unit's own min/max limits.

The runaway guard is off by default. Turn on **Runaway guard** in the automation to make every run switch a unit off when the room has passed the setpoint in the direction that unit is working. **Runaway guard tolerance** sets how many degrees past the setpoint the room must be first. The default is 0.5 °C, and 0 acts at the setpoint. The guard covers a unit turned on outside this automation or restored after a Home Assistant restart. An air conditioner in heat is switched off at or above the room target plus the tolerance, and one in cool at or below the room target minus the tolerance. A radiator valve is switched off only when it reports that it is still heating. A valve left idle in heat mode stays in that mode. A unit switched off by this guard stays off. A later dial request does not turn a radiator valve back on. Air conditioning assist can turn an air conditioner back to heat when its conditions are met. An area with no temperature sensor uses the units' own sensors, which read warm while a radiator valve heats, so add a room temperature sensor to such an area before turning the guard on.

## Releases

Versions are Git tags of the form `vMAJOR.MINOR.PATCH`. A tag with a hyphenated suffix, such as `v1.1.0-rc.1`, is a pre-release. Pushing the tag runs `.github/workflows/release.yml`. The workflow checks that `esphome.project.version` in `esphome/thermostat-common.yaml` equals the tag with the leading `v` and any pre-release suffix removed, then opens a GitHub release. The release notes are the annotated tag message. A lightweight tag has no message, and the workflow fails.

A change to the blueprint inputs, the `node` field on the thermostat events, or the `esphome.<node>_set_*` actions is breaking and takes a new major version. Set `project.version` to that version and commit it before tagging.

`v1.0.0` is the first release. It breaks automations imported from earlier unversioned `main`: the Room targets entity input is removed, each automation selects one thermostat, and the firmware that publishes project `howels.thermostat` and the Node name sensor must be flashed before that thermostat appears in the list. One automation per device uses the same blueprint.

`v1.0.1` keeps sending the room list when a climate device does not respond. Re-import the blueprint from that tag. The firmware change is the version string only.

`v1.1.0` adds the runaway guard, off by default. The new inputs **Runaway guard** and **Runaway guard tolerance** are optional, so existing automations keep working and the guard stays off until it is turned on. When on, each run switches off an air conditioner that is heating or cooling past the room target by more than the tolerance, and a radiator valve that is still heating past it. The guard covers units switched on outside the automation and units restored after a Home Assistant restart. The release workflow uses `actions/checkout@v7`. The firmware change is the version string only. Re-import the blueprint from `main` or from `v1.1.0`.

`v1.2.0` adds optional **Radiator valves** and **Air conditioning** selectors on each room. Leave them empty to auto-select from the area. With Abstract Thermostats installed, empty selectors are filled from the area and saved so they appear in the automation UI; edit a filled list to override, or clear it and save to re-discover. Existing automations keep working. The firmware change is the version string only. Re-import the blueprint from `main` or from `v1.2.0`.

`v1.6.0` draws the dial as a Nest ring and the menus in Material Design. Heat is an orange ring at the glass edge, cool is blue, heat and cool together is gold, and idle is grey. The ring is a dark shade of that colour, with a brighter arc for the gap between the room and the setpoint, and a white circle on the setpoint. Menus use Material Design Icons and Roboto, with a heavy round focus ring in amber, white, or cyan. Flash this on a WT32S3-21S and on a CrowPanel. The Abstract Thermostats integration is unchanged.

`v1.5.0` adds the Elecrow CrowPanel 2.1 inch rotary display. The menus stay in `thermostat-common.yaml`. Both panels are 480×480, so the pages are not scaled. The WT32S3-21S package keeps its panel, encoder, backlight, RGB ring and vibration motor. The CrowPanel has no RGB ring and no vibration motor. A touch wakes the backlight. The Elecrow encoder pins are swapped so a clockwise turn matches the WT32S3-21S. An existing WT32S3-21S on 1.4.0 does not need this firmware. Flash `thermostat-elecrow-21.yaml` for a CrowPanel. Abstract Thermostats 0.8.0 attaches extra screens to the same entry.

`v1.4.0` adds a room hub. From a room on the main hub, one click opens the temperature page and the next opens the room menu. Back from the room menu returns to the main hub. The temperature page states whether the room is on a schedule or under manual control, including a hold. The room menu sets Off, Heat, Cool, or Heat/Cool, and lists up to six schedules. Choosing the schedule already in effect clears a hold and resumes it. Clear schedule leaves the room on manual control. The focus ring around a selected icon is 3 pixels wide. Flash this firmware and re-import the blueprint from `v1.4.0`. Abstract Thermostats 0.7.0 sends the schedule list and applies the new dial events when it owns the dial.

From the repository root, after the version commit is on `main`:

```bash
git tag -a v1.0.0 -m "v1.0.0

Breaking: select the thermostat in each automation. Flash the 1.0.0 firmware first."
git push origin v1.0.0
```

Import a pinned blueprint from `https://github.com/howels/esphome-thermostat/blob/vX.Y.Z/blueprints/thermostat_rooms.yaml`. The `source_url` in the blueprint tracks `main`.

## Attribution

Based on [kancelott/neo-nesp](https://github.com/kancelott/neo-nesp) (forked from `velijv/nesp`), which provided the WT32S3-21S hardware configuration, ST7701S display initialisation, colour palette, and original LVGL dial layout.
