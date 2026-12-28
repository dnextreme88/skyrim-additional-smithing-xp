# Additional Smithing XP

SKSE plugin for Skyrim Special Edition / Anniversary Edition. Mining, smelting and tanning give Smithing XP. You may also display the XP messages, your progress to the next level, and the Smithing XP bar - all configurable with MCM.

- **Messages:** a corner message shows the XP you earned
- **Ore and geode veins:** Smithing XP for each ore or soul gem, from the mining spot or by swinging a pickaxe
- **Tanning racks and smelters:** Smithing XP for each craft, with the game's own Smithing bar shown in the menu

## Required Mods

Use the version of each that matches your game version.

| Mod | Needed for |
|---|---|
| [SKSE64](https://skse.silverlock.org/) | Loading the plugin |
| [SkyUI](https://www.nexusmods.com/skyrimspecialedition/mods/12604) | The Mod Configuration menu |
| [MCM Helper](https://www.nexusmods.com/skyrimspecialedition/mods/53000) 1.4 or newer | Mod settings page |
| [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) | Finding the game's functions |

If the plugin does not load, install the latest [Microsoft Visual C++ Redistributable (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe).

## Compatibility

### Game versions

| Version | Status |
|---|---|
| 1.7.104 | Tested |
| Below 1.7.104 | Should work, not tested |
| Skyrim VR | Not supported |

### Other mods

- **Modded tanning racks and smelters** work if they use the game's `CraftingTanningRack` or `CraftingSmelter` keyword.
- **Mods that link these benches to Smithing** (the "Uses Skill" setting) work, but the amount from this mod's settings is used.
- **Mods that give XP for these benches with a script** add theirs on top of this. Turn one of them off, or set this mod's amount to 0.
- **Mining mods** work, because the game's mining script is not replaced. Mods that also give mining XP add theirs on top.
- **Modded ore and geode veins** count if they use the game's `MineOreScript`.

No game records are edited, so load order does not matter. `AdditionalSmithingXP.esp` is a light plugin and only registers the settings page.

## Installation

1. Download the zip from the latest release.
2. Install it with your mod manager (eg. Vortex) and enable `AdditionalSmithingXP.esp`.
3. Start the game through SKSE.

## Settings

| Setting | Default | Notes |
|---|---|---|
| Mining XP, per ore or soul gem | 25 | Amount of XP given to player for each ore mined from ore veins, or soul gem mined from geode veins |
| Smelter XP, per craft | 25 | Amount of XP given to player when smelting ores |
| Tanning Rack XP, per craft | 25 | Amount of XP given to player when using the Tanning Rack object |
| Show Smithing Bar | On | Show the Smithing bar on the UI, which is usually found on the lower right screen. In vanilla Skyrim, the weight, health bar, and gold are shown there and if this is on, it shows the Smithing bar instead, similar to the one shown on workbenches and grindstones |
| Show XP Messages | Off | Shows how much XP is added based on the configured setting. Acts as a notification |
| Show Level Progress | Off | Adds your progress to the next level to XP messages, as the percentage already earned (eg. 40 of 100 XP shows 40%). Needs Show XP Messages on |

Set an XP amount to 0 to turn it off. Changes made in the MCM are saved in `Data/MCM/Settings/AdditionalSmithingXP.ini` and apply to every save. The defaults are in `Data/MCM/Config/AdditionalSmithingXP/settings.ini`.

### XP bonuses

The amounts above are before bonuses. Skyrim multiplies them by any bonus you have, such as The Lover Stone or being Well Rested. For example, 20 XP with The Lover Stone (15% faster) gives 20 x 1.15 = 23 XP.

The log lists the bonuses that applied:

    Tanning: +23.00 Smithing XP (12% to next level)
    XP bonuses: The Lover Stone (x1.15)

It is in `Documents/My Games/Skyrim Special Edition/SKSE/AdditionalSmithingXP.log` and starts over each time you launch the game. Bonuses that another mod's DLL adds are part of the XP shown, but are not listed.

## Building from source

Set up once, in PowerShell:

    winget install Git.Git
    winget install Xmake-io.Xmake
    winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"

Open a new PowerShell window in this folder and fetch the library:

    git clone --depth 1 --branch v22.5.0 --recurse-submodules https://github.com/alandtse/CommonLibSSE-NG lib/commonlibsse-ng

Build:

    xmake f -c -m releasedbg -y
    xmake
    Compress-Archive -Path mod\*, README.md, CHANGELOG.md, LICENSE -DestinationPath AdditionalSmithingXP.zip -Force

The first build compiles the whole library, so it takes a while. Later builds only compile this mod.

Do not set `COMMONLIB_PREBUILT` with Visual Studio 2022. The library's ready-made copy is built with a newer
compiler (v145), so linking fails with `unresolved external symbol __std_replace_copy_2`.

### Releases

Get the updated version on the Releases page. The version goes from `V1.0` to `V2.0`, or to `V1.1` if the pull
request description says `minor release`.

Commit messages follow [Conventional Commits](https://www.conventionalcommits.org/): `type: description`, e.g.
`feat: ...`, `fix: ...` or `chore: ...`. Keep them to 100 characters or fewer. Commit titles become the release notes.

## License

Licensed under GPL-3.0 (see `LICENSE`), as required by CommonLibSSE-NG, the library this mod is built with. You may share or modify this mod, but if you distribute the DLL or a modified version, you must also provide its source code under the same license.
