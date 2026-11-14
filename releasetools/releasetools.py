# Copyright (C) 2026 The LineageOS Bring-up Contributors
# Licensed under the Apache License, Version 2.0.
# SPDX-License-Identifier: Apache-2.0
"""Vee3 OTA hooks for the legacy TWRP property namespace (Python 2.7/3)."""

DEVICES = ("E425", "E430", "E431", "E435", "vee3")
RECOVERY_KEYS = ("ro.build.product", "ro.product.device", "ro.cm.device")


def _legacy_recovery_assertions(info):
    product = info.info_dict.get("build.prop", {}).get("ro.product.device")
    if product not in DEVICES:
        raise ValueError("Vee3 releasetools loaded for an unexpected product: %r" % product)

    needle = 'abort("E3004:'
    matches = [(index, command) for index, command in enumerate(info.script.script)
               if needle in command and command.lstrip().startswith("assert(")]
    if len(matches) != 1:
        raise ValueError("Vee3: expected exactly one device assertion; refusing to weaken it")

    index, command = matches[0]
    if 'getprop("ro.product.device") == "vee3"' not in command:
        raise ValueError("Vee3: original assertion does not accept vee3")

    checks = ['file_getprop("/default.prop", "%s") == "vee3"' % key
              for key in RECOVERY_KEYS]
    if all(check in command for check in checks):
        return
    if any('file_getprop("/default.prop", "%s")' % key in command
           for key in RECOVERY_KEYS):
        raise ValueError("Vee3: unknown partial recovery fallback; refusing to overwrite")

    # This hook runs AFTER the normal assertion has been generated, but BEFORE
    # update-binary executes it. Retain every original alias and the E3004 abort.
    # Read the running recovery ramdisk, not the installed /system identity.
    offset = command.index(needle)
    info.script.script[index] = (command[:offset] + " || ".join(checks) +
                                " || " + command[offset:])


def FullOTA_Assertions(info):
    _legacy_recovery_assertions(info)


def IncrementalOTA_Assertions(info):
    _legacy_recovery_assertions(info)


def VerifyOTA_Assertions(info):
    _legacy_recovery_assertions(info)
