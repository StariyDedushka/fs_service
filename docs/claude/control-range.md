# Control Range â€” unified across device 102 and 212

## One shared mechanism, not two

`DevicePage.qml`'s control-range UI has always been *one* QML block, not two
separate implementations â€” the same `SnapSlider`/`CustomComboBox` instances are used
regardless of device model. Only their property bindings differed per
`DeviceStatus.modelDevice`, and that's what unification changed â€” no new component,
no `ControlRange102.qml`/`ControlRange212.qml`.

## Why 102 differed, and why it was a leftover, not a real constraint

`Protocol102`'s control range is stored as a single flags byte against fixed
boundary tables (`{2,8,15,25,30}` / `{20,30,50,65,80}`) â€” the *same* tables
`DevicePage.qml` already hardcodes for both models. `rangesToFlags()` already
supports arbitrary contiguous multi-segment spans, not just one adjacent pair â€” so
nothing at the protocol level actually restricted 102's slider to single-segment
mode. The single-handle-pair UI restriction was a leftover implementation
difference, not a device capability limit.

## What changed

All in `src/ui/qml/DevicePage.qml`:

- `tempCombo.enabled`: `DeviceStatus.modelDevice !== "212"` (true for 102 *and*
  si3k) â†’ `DeviceStatus.modelDevice === "si3k"`. The discrete 4-preset combo is now
  si3k-only, matching 212 (which never had it).
- `sliderTemperature.threeHandleMode`: `DeviceStatus.modelDevice === "212"` â†’
  `DeviceStatus.modelDevice !== "si3k"`. 102 now gets the same free two-handle drag
  mode 212 already had.
- `sliderHumidity.threeHandleMode`: was an explicit `if/else` (`102`â†’false,
  `212`â†’true, elseâ†’false) â€” simplified to the identical single-expression form as
  the temperature slider, `DeviceStatus.modelDevice !== "si3k"`. Both sliders now
  share not just the same component but the literal same gating expression.

## What stayed the same â€” the one real capability difference

`externalSensorBar.enabled: DeviceStatus.modelDevice === "212"` â€” **unchanged**.
`Protocol102::integratedControlRange() == true` (single combined range, no separate
internal/external sensors) vs. `Protocol212`'s `false` is a real, protocol-level
difference: 102 genuinely cannot set separate internal/external ranges. This is not
a UI leftover and must not be unified away.

## Backend â€” no changes needed

`DeviceStatus::getControlRangeLower/Upper`/`setControlRange`/`applyDeviceSettings()`
were already fully model-agnostic before this change. No protocol, command, or data
format changes anywhere. Switching device (102â†”212) already goes through
`resetDeviceStatus()` on any intervening disconnect, so no stale "wrong device" UI
state risk was introduced or found.

## 212 numeric ranges + disable (customer feedback 2026-09-29)

212 stores plain numeric bounds, so its UI is now a free two-handle `RangeSlider`
(step 1) instead of the checkpoint `SnapSlider`: internal temperature -40..+70 °C,
external -30..+50 °C, humidity 0..100 %. 102 keeps the checkpoint slider because its
protocol only has a flags byte over fixed boundaries (2/8/15/25/30, 20/30/50/65/80) --
a device limitation, not UI.

"Êîíòðîëü òåìïåðàòóðû"/"Êîíòðîëü âëàæíîñòè" checkboxes switch a channel off:
212 writes its own sentinel `-110` (reference tool FSTool's `kNotControlledValue`),
102 writes an all-zero flags byte. Both are rendered as "-" in reports; the chart
skips the boundary lines for a disabled channel. `SerialManager::writeControlRange()`
no longer drops disabled (0/0, -110) entries -- dropping them made "off" impossible.

Two real bugs fixed along the way:

- `Protocol212::buildWriteControlSettingsCommand()` assigned EEPROM offsets by
  `std::map` iteration order (`shift++`), so a missing/disabled channel shifted every
  later channel onto another sensor's address. Offsets are now chosen per sensor.
- Seeding the sliders from the device triggered their write-back handler, snapping
  5..55/15..60 to the old checkpoints and putting 2..30/20..65 into reports. A
  `seedingRanges` guard now makes programmatic seeding side-effect free.

## Regression tests and field diagnostics

`tests/serial/test_control_range_writes.cpp` locks down: 212 per-sensor EEPROM
offsets even when channels are missing/disabled, the -110 disabled sentinel, and
102's temperature+humidity flags (including that humidity control is writable at all).

Field diagnostics added to the connect/save path (`serialmanager.cpp`) so a tester's
log alone shows what happened: `Control range read: type N = lower..upper`,
`Writing control range: ...`, `Verification date raw BCD bytes: ...`,
`Settings write verified` / `Settings write verification FAILED for: ...`.