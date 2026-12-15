# Ward 360 Tweaks SOT

A patch by tonycubed2 for **360 Ward** by Averoze (Nexus 156225), used with **Perfectly Valid Wards** (Nexus 153401).

Nexus page: https://www.nexusmods.com/skyrimspecialedition/mods/156650

## What it does

- **MCM slider "360 shield at level"** (default 50): the Restoration level at which wards become the full 360° sphere. Below that level the ward is a front-facing shield.
- **Blocking follows the shield (new in version 5):** below the level, the ward only blocks hits that come from the front. At or above the level it blocks from every side. This works per actor, so NPC mages follow their own Restoration skill.
- **Scroll of 360 Ward:** always casts the 360° sphere. SPID gives one to mage-type NPCs (Mage, Wizard, Conjurer, Necromancer and similar) with a 15% chance.
- Its own ward hit-effect mesh (`Meshes/wardtweaks/wardbodyfx.nif`).

## Requirements

- 360 Ward, version 6
- Perfectly Valid Wards 3.0.2
- SKSE, Address Library, SkyUI, Spell Perk Item Distributor (SPID)

## Settings

`SKSE/Plugins/SOTWardAngle.ini`

```
[General]
fFrontAngle=90
```

How far the front-facing ward reaches, in degrees either side of straight ahead (10–180). 90 = the front half.

## How the blocking fix works

Perfectly Valid Wards uses one global blocking angle for every ward. `SOTWardAngle.dll` finds Perfectly Valid Wards' angle check in memory. When the defending actor's ward is running one of this patch's front-facing effects, it rejects hits from outside the front cone. If a future Perfectly Valid Wards update changes that code, the DLL patches nothing and says so in `Documents\My Games\Skyrim Special Edition\SKSE\SOTWardAngle.log`.

## Repository layout

| Folder | Contents |
|---|---|
| `mod/` | Main file, exactly as installed (ESP, scripts and script source, mesh, SPID file, DLL and INI) |
| `mod-mysticism/` | Mysticism file (for 360 Ward's Mysticism option and Mysticism 2.5) |
| `SOTWardAngle/` | Source of `SOTWardAngle.dll` (CommonLibSSE-NG) |
| `release/Ward360TweaksSOT.zip` | Main file uploaded to Nexus |
| `release/Ward360TweaksSOT-Mysticism.zip` | Mysticism file uploaded to Nexus |
| `VERSION` | Version number shown on Nexus |
| `CHANGELOG.txt` | Changelog posted to Nexus, one line per change |

## License

`SOTWardAngle.dll` and its source are GPL-3.0-or-later (required by CommonLibSSE-NG, which it links). See `LICENSES.txt` for every part of the mod, third-party notices and the Corresponding Source. AI use is described in `nexus/ai-disclosure.txt`.

## Credits

Averoze for 360 Ward, kittytail for the original ward mesh, and the Perfectly Valid Wards author.
