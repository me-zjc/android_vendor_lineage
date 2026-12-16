# Power on when plugged in

The shared mobile product includes `lineage_charge_boot` independently of the
charger animation. It uses the `charger` init event, not an Android boot receiver.
A bootloader that handles charging entirely in firmware must first support entering
Android charger mode. The normal charger must still handle unplug and the power key.

Bring the `Settings` homepage entry, `LineageParts` page, `vendor/lineage` helper
and `device/lineage/sepolicy/common` policy together. Build with
`m Settings LineageParts lineage_charge_boot selinux_policy` before building the ROM.
Installing an APK alone does not change off-mode charging.

The entry is directly above System on the Settings homepage. To test the page
independently of the homepage, run:

```
adb shell am start -n org.lineageos.lineageparts/.PartsActivity -a org.lineageos.lineageparts.parts.custom_settings
```

`charger/Android.mk` selects one init script using existing board flags:

- `BOARD_USES_METADATA_PARTITION=true`: `/metadata` must be mounted in first stage.
- Otherwise, `BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE=ext4`: the device must provide
  `/dev/block/by-name/cache` and a separate `/cache` mount point.
- Neither: no init script is installed. Without a status report the switch is
  disabled. Never use `/data/cache` as a substitute in charger mode.

LineageParts uses a standard Settings `SwitchPreference`. Only init writes or
removes the marker. During normal boot and after each request, the helper reports
what is on disk without executing the charger-mode boot logic. To diagnose a
switch that does not change, compare these two properties after tapping it:

```
adb shell getprop sys.lineage.charge_boot_request
adb shell getprop sys.lineage.charge_boot_status
```

The request is empty until the first change after boot. Status is `1` for on,
`0` for off, `error` for an inaccessible or invalid marker, and empty if the
helper has not reported. Neither property is needed during off-mode charging.

The marker is `charge_boot/enabled` under the selected mount. Removing it or
wiping the backing partition restores charge-only mode. The helper uses Android's
`BatteryMonitor` and requires readable battery presence, capacity and charger
online state. Devices with vendor-only power reporting need separate validation.

## Device checks

1. With the switch off, power down unplugged, then connect power. Check the
   stock animation, unplug shutdown and long-press power-on behavior.
2. Enable the switch as an admin, reboot normally and confirm it stays checked.
   Power down unplugged, then connect power with at least 3% charge. Verify a
   single normal boot, including writable cache if boot continues in place.
3. At less than 3%, check that the phone charges before starting. Disconnecting
   power before the threshold should leave shutdown to the stock charger.
4. Disable the switch and repeat step 1. Repeat with wireless power if supported.
