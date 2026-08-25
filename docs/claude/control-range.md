# Control Range — unified across device 102 and 212

## One shared mechanism, not two

`DevicePage.qml`'s control-range UI has always been *one* QML block, not two
separate implementations — the same `SnapSlider`/`CustomComboBox` instances are used
regardless of device model. Only their property bindings differed per
`DeviceStatus.modelDevice`, and that's what unification changed — no new component,
no `ControlRange102.qml`/`ControlRange212.qml`.

## Why 102 differed, and why it was a leftover, not a real constraint

`Protocol102`'s control range is stored as a single flags byte against fixed
boundary tables (`{2,8,15,25,30}` / `{20,30,50,65,80}`) — the *same* tables
`DevicePage.qml` already hardcodes for both models. `rangesToFlags()` already
supports arbitrary contiguous multi-segment spans, not just one adjacent pair — so
nothing at the protocol level actually restricted 102's slider to single-segment
mode. The single-handle-pair UI restriction was a leftover implementation
difference, not a device capability limit.

## What changed

All in `src/ui/qml/DevicePage.qml`:

- `tempCombo.enabled`: `DeviceStatus.modelDevice !== "212"` (true for 102 *and*
  si3k) → `DeviceStatus.modelDevice === "si3k"`. The discrete 4-preset combo is now
  si3k-only, matching 212 (which never had it).
- `sliderTemperature.threeHandleMode`: `DeviceStatus.modelDevice === "212"` →
  `DeviceStatus.modelDevice !== "si3k"`. 102 now gets the same free two-handle drag
  mode 212 already had.
- `sliderHumidity.threeHandleMode`: was an explicit `if/else` (`102`→false,
  `212`→true, else→false) — simplified to the identical single-expression form as
  the temperature slider, `DeviceStatus.modelDevice !== "si3k"`. Both sliders now
  share not just the same component but the literal same gating expression.

## What stayed the same — the one real capability difference

`externalSensorBar.enabled: DeviceStatus.modelDevice === "212"` — **unchanged**.
`Protocol102::integratedControlRange() == true` (single combined range, no separate
internal/external sensors) vs. `Protocol212`'s `false` is a real, protocol-level
difference: 102 genuinely cannot set separate internal/external ranges. This is not
a UI leftover and must not be unified away.

## Backend — no changes needed

`DeviceStatus::getControlRangeLower/Upper`/`setControlRange`/`applyDeviceSettings()`
were already fully model-agnostic before this change. No protocol, command, or data
format changes anywhere. Switching device (102↔212) already goes through
`resetDeviceStatus()` on any intervening disconnect, so no stale "wrong device" UI
state risk was introduced or found.
