from __future__ import annotations

from dataclasses import dataclass
from typing import Dict, List, Optional, Tuple

APPLE_VENDOR_ID = 0x05AC

REASON_CLASSIC = ("same chip as the nano 3G and Rockbox's bootloader supports it, but GotchiPod has no "
                  "screen, power or hard-disk drivers for it yet")
REASON_OTHER_CHIP = "different chip, no Rockbox bootloader"
REASON_PORTALPLAYER = ("Rockbox installs differently on these (ipodpatcher), and GotchiPod has no "
                       "drivers for them")

@dataclass(frozen=True)
class Model:
    id: str
    name: str
    soc: str
    disk_pids: Tuple[int, ...]
    dfu_pids: Tuple[int, ...] = ()
    wtf_pids: Tuple[int, ...] = ()
    family_ids: Tuple[int, ...] = ()
    updater_family_ids: Tuple[int, ...] = ()
    enabled: bool = False
    reason: str = ""
    rockbox_platform: str = ""
    bootloader_file: str = ""
    bootloader_sha256: str = ""
    notes: str = ""

    @property
    def dfu_pid(self) -> Optional[int]:
        return self.dfu_pids[0] if self.dfu_pids else None

NANO_3G = Model(
    id="ipod-nano-3g", name="iPod nano 3rd generation (A1236)", soc="S5L8702",
    disk_pids=(0x1262,), dfu_pids=(0x1223,), wtf_pids=(0x1242,),
    family_ids=(12,), updater_family_ids=(26,),
    enabled=True,
    rockbox_platform="ipodnano3g",
    bootloader_file="bootloader-ipodnano3g.ipod",
    bootloader_sha256="25e205503590ad7a6a0334cb6af6436ebc0a95d6169755e4376b68c01a432bd4",
)

CLASSIC = Model(
    id="ipod-classic", name="iPod classic 6th/7th generation", soc="S5L8702",
    disk_pids=(0x1261,), dfu_pids=(0x1223,), wtf_pids=(0x1241, 0x1245, 0x1247, 0x1250),
    updater_family_ids=(24, 33, 35, 38),
    reason=REASON_CLASSIC,
)

NANO_4G = Model(
    id="ipod-nano-4g", name="iPod nano 4th generation", soc="S5L8720",
    disk_pids=(0x1263,), dfu_pids=(0x1225,), wtf_pids=(0x1243,), updater_family_ids=(31,),
    reason=REASON_OTHER_CHIP,
)
NANO_5G = Model(
    id="ipod-nano-5g", name="iPod nano 5th generation", soc="S5L8730",
    disk_pids=(0x1265,), dfu_pids=(0x1231,), wtf_pids=(0x1246,), updater_family_ids=(34,),
    reason=REASON_OTHER_CHIP,
)
NANO_6G = Model(
    id="ipod-nano-6g", name="iPod nano 6th generation", soc="S5L8723",
    disk_pids=(0x1266,), dfu_pids=(0x1232,), wtf_pids=(0x1248,), updater_family_ids=(36,),
    reason=REASON_OTHER_CHIP,
)
NANO_7G = Model(
    id="ipod-nano-7g", name="iPod nano 7th generation", soc="S5L8740",
    disk_pids=(0x1267,), dfu_pids=(0x1234,), wtf_pids=(0x1249, 0x124A), updater_family_ids=(37,),
    reason=REASON_OTHER_CHIP,
)

PP_1G_4G = Model(
    id="ipod-1g-4g", name="iPod 1st-4th generation, photo and mini", soc="PortalPlayer",
    disk_pids=(0x1201, 0x1202, 0x1203, 0x1204, 0x1205, 0x1206, 0x1207, 0x1208),
    reason=REASON_PORTALPLAYER,
)
PP_5G = Model(
    id="ipod-5g-video", name="iPod 5th generation (video) and 5.5G", soc="PortalPlayer",
    disk_pids=(0x1209,), reason=REASON_PORTALPLAYER,
)
NANO_1G = Model(
    id="ipod-nano-1g", name="iPod nano 1st generation", soc="PortalPlayer",
    disk_pids=(0x120A,), reason=REASON_PORTALPLAYER,
)
NANO_2G = Model(
    id="ipod-nano-2g", name="iPod nano 2nd generation", soc="Samsung S5L8701",
    disk_pids=(0x1260,), reason=REASON_PORTALPLAYER,
)

MODELS: List[Model] = [NANO_3G, CLASSIC, NANO_4G, NANO_5G, NANO_6G, NANO_7G,
                       PP_1G_4G, PP_5G, NANO_1G, NANO_2G]

for _m in MODELS:
    assert _m.enabled or _m.reason, "model %s is disabled without a reason" % _m.id
    assert not _m.enabled or (_m.rockbox_platform and _m.bootloader_file and _m.bootloader_sha256 and _m.dfu_pids)

def by_id(model_id: str) -> Optional[Model]:
    for m in MODELS:
        if m.id == model_id:
            return m
    return None

def enabled_models() -> List[Model]:
    return [m for m in MODELS if m.enabled]

def by_disk_pid(pid: int) -> Optional[Model]:
    for m in MODELS:
        if pid in m.disk_pids:
            return m
    return None

def by_updater_family(fid: int) -> Optional[Model]:
    for m in MODELS:
        if fid in m.updater_family_ids:
            return m
    return None

def by_family(fid: int) -> Optional[Model]:
    for m in MODELS:
        if fid in m.family_ids:
            return m
    return None

def by_dfu_pid(pid: int) -> List[Model]:
    return [m for m in MODELS if pid in m.dfu_pids]

def dfu_pid_is_ambiguous(pid: int) -> bool:
    return len(by_dfu_pid(pid)) > 1

def accepts_dfu_pid(model: Model, pid: int) -> bool:
    return model.enabled and pid in model.dfu_pids

def known_apple_pids() -> Dict[int, str]:
    out: Dict[int, str] = {}
    for m in MODELS:
        for p in m.disk_pids:
            out[p] = m.name + " (disk mode)"
        for p in m.dfu_pids:
            out.setdefault(p, "iPod in DFU mode")
        for p in m.wtf_pids:
            out[p] = m.name + " (Apple recovery image)"
    return out
