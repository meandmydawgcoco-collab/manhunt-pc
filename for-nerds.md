# Manhunt PC: technical notes

## The game
- Manhunt, Xbox, Europe. XBE title id `0x54540019`, region mask `0x4`, version `0x2`, entry `0x1FE908`, every XDK
  library 5849. `default.xbe` SHA-1 `15cbf961638eeb90404977f366519c800e5359c6`. All read from the XBE header.
- Libraries: XAPILIB, D3D8 (LTCG), DSOUND, XMV, XVOICE, LIBC, XGRAPHCL, D3DX8. Audio is Miles Sound System
  (its own MSSMIXER section), movies are XMV.
- A redump image has the game partition at `0x18300000`; `tools/extract_xbe.ps1` and the runtime both find it.

## Recompiler
[XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp), pinned in `CMakeLists.txt`. `xbe_symbols` matches the XDK
libraries (`config/game.toml`), `xbe_recomp` turns the x86 code into C++ in 64 partitions. Release builds ship the
compiler instead of the code: the first start translates the player's own XBE into `Manhunt.dll`.

## What needed work

### D3D8 is link-time code generated
`xbe_symbols` finds the functions but not the globals and three calling conventions. Found by disassembly
(`config/fixes.toml`, merged into `game.toml` by `tools/merge_fixes.ps1` on every build):

| Name | Value | Proof |
| --- | --- | --- |
| `D3D_DeferredTextureState` | `0x29B900` | SetTextureStageState `0x28B27C` stores `[stage*32+type]` |
| `D3D_DirtyFlags` | `0x29DFC0` | ORs at `0x28B265` and `0x28B2A6` |
| `D3D_RenderState` | `0x29DFC8` | simple SetRenderState `0x28AFD0` (state < 0x5C, encode table `0x2CF6E8`), store at `0x28AFED` |
| `D3D_Streams` | `0x29EF98` | `[n*12]` stride at `0x294B67`, buffer at +8 at `0x294C0F` |
| `D3D_FvfShader` | `0x29EE80` | device init `0x296E4A` stores it at device+`0x794` |
| `CDevice_KickOff` | stack | |
| `D3D_BlockOnResource` | eax | the signatures take it for `D3DResource_IsBusy` |
| `D3D_InternalRelease` | esi | |

Without `D3D_FvfShader` the first draw read guest address 4 (`0x293AD0`, device+0x794 null).

### `push ds` / `push es` (SDK patch 0001)
Zydis reports a segment register push with the register's 16 bit width, so the generated code pushed 2 bytes, while
the matching `pop` takes 4 in 32 bit code. Miles' plug-in loader (`0x21FF07`) saves `ds`/`es` around a call; the
stack ended up 2 bytes off and `esi` came back as garbage, crashing with a write to `0x414` in `0xD7EE0`. The patch
emits a 4 byte push. It changed 330 pushes in this game. `cmake/apply_sdk_patches.cmake` applies it idempotently.

### Saves screen
The save list formats each save's date as `dd mmm yyyy` with a month name table; a slot whose date was never
written (month 0) indexed outside it and `strlen`ed null (`0x15C4F0`). Hook at `0x15C50D`
(`src/game/save_date.cpp`): a day or month out of range jumps to `0x15C5E2`, the game's own dashes path.

### Mouse look (`src/game/mouse_look.cpp`, `src/app/keyboard.cpp`)

The player (`[0x301990]`, 0x1291D60 in the first level) has his heading at +0x340 in degrees and the camera's height at
+0x864 (-50 to 60). `0xFF060` is the game's own turn, with the flags that stop it (+0x3F8, +0x3F4, +0x3FC, bit 0x800 of
+0x338). His update reads the look stick at `0x17100F`, only while under control: a `[[hook]]` there adds the mouse to
both, so nothing goes through the stick's curve or its dead zone. In the first person view (bit 0x40000 of +0x844) it adds
to the stick (+0x4A0) instead.

Sidestepping is the game's own "Dual thumbstick movement" (`0x2ECA7C`, copied by the player's update at `0x175885`): it is
switched on while keyboard and mouse are in use, and the player's own choice is put back in menus and when a controller is
picked up. No hook call for 250 ms means a menu, a cutscene or a video: the keys take their menu meaning and the pointer is
let go.

### Ultrawide and field of view (`src/game/widescreen.cpp`, `src/app/wide.cpp`, SDK patch 0007)

`0x18A660` gives the world's camera its view window each frame (`RwCameraSetViewWindow` is `0x1E80A0`): the camera's own
size (`0x400480`, 0.70 x 0.547), plus what the game adds on a widescreen TV (`0x4004E8`, +0.04 x -0.06), over the zoom
(`0x400478`). The hook at `0x18A6A9` changes what is added, so zooms and the game's culling follow.

2D pictures go through RenderWare's own vertex program (position times c0 plus c1, no projection) with the depth test off.
The patch draws those narrower around the middle. A vertex within 8 pixels of a side stays there, and a draw that reaches
both sides (fades, film grain, tape noise) is left alone. Videos (XYZRHW) are always narrowed. The lock-on arrows
(`0x1057B0`) are 2D but mark a place in the world: a hook moves them 100 screens to the right, which the shader takes back
off instead of narrowing them. Lamp glows keep the depth test on, so they are not touched. The render scale grows with the
width, or the 640 pixel wide frame would be stretched.

The camcorder view of an execution is drawn into a 512x512 picture (`0x17D0E0`) that is stretched over the frame, which the
patch does not touch: shadows use such pictures too. Hooks at the calls that write its text make "REC" and the time
narrower, and one at `0x145BB5` does the same to the glow over it, or the numbers would run together.

### Item glow and character shadows (`config/fixes.toml`, SDK patch 0008)

RenderWare draws small 3D effects (under 8 KB of vertices, no indices) by writing them into the push buffer between
`D3DDevice_BeginPush` (`0x292790`) and `D3DDevice_EndPush` (`0x2927F0`). Neither had a signature match, so the glow around
items (`0x13E8A0` queues it, `0x142780` draws it) and the shadows of characters never appeared. Named, the SDK runs them.
The shadow picture then had a line on two sides: the XDK moves 2D positions by 0.53125 pixels, which the console rounds to
0.5 and Direct3D 12 does not, so the first row and column were missed. Patch 0008 pulls exactly that position to 0.

Then only the outline of a shadow was left. The picture is read as X8R8G8B8, whose alpha is 1, but the renderers gave what
the game had drawn into the target's alpha (0 inside the figure), and the alpha test dropped those pixels. Patch 0011
makes the alpha of such a target 1, as the texture loader already did for pictures from memory.

### 16:9 (`src/app/wide.cpp`, SDK patch 0011)

The game's widescreen view window is 0.74 x 0.487, 1.52 across, shown on 1.78: 17% too wide. The width added now follows
the frame's shape at every size, and 2D is narrowed from its own 4:3, not from 16:9.

### Palettes (`config/fixes.toml`, SDK patch 0006)

The Controls page draws its text with a palette (P8) font. `D3DDevice_SetPalette` (`0x28E470`) had no signature match, so
palette textures used whatever palette was there; and its memory had been a render target before, which the SDK still showed
in its place, as it already avoided for DXT textures.

### `--game` (SDK patch 0002)
`--game="<image>"` (or `--game "<image>"`) mounts a disc image from anywhere, so RecompLauncher can pass the player's file.
A program that starts another one quotes the whole argument, `"--game=D:\My Games\x.iso"`, so the line is split with
`CommandLineToArgvW`. Until v0.1.7 only the first two forms worked, and a path with a space was cut at the space.

### Language (SDK patch 0010)
The game asks the console for its language (`ExQueryNonVolatileSetting` 7, and the EEPROM image) and opens the matching
`.gxt` texts. `language` in `settings.toml` is what it is told: 1 English, 3 German, 4 French, 5 Spanish, 6 Italian.

### Lost letters (SDK patch 0004)
RenderWare keeps its own pool of vertex buffers (`0x1F1040`): it takes one whose reference bits and lock stamp (header + 8)
say the GPU is done with it, asking `IsFencePending`. The library stamps a buffer as `SetStreamSource` unbinds it
(`0x28EDBD`); the host's replacement did not, so every buffer looked free and a text's vertices were overwritten by a later
one before the render thread read them ("SELECT SCENE" kept the 24 vertices past "SETTINGS"' 48: "CENE"). The patch stamps
it with the current fence. `0x2926B0` is also `BlockOnResource`, not `IsBusy`: it waits and returns nothing.

### Videos (SDK patch 0005)
Video frames are YUY2 textures drawn between `Begin` (`0x290460`) and `End` (`0x2904A0`), which the symbol finder missed: the
quad was only drawn at the next replaced call, with that draw's texture and shader. With both named it draws in place; the
patch adds immediate mode in screen space (FVF 0x104, XYZRHW), which the SDK did not support.

## HD texture packs
The runtime replaces a texture when `textures\replacement` has an image named `WxH_<key>_*.dds`, where key is
`gpu::Hash(level0, Hash([format, w, h] as u32))`, then the 1024 byte palette for P8 (`runtime/gpu/shaders.cpp`;
note the final `mix(seed ^ k0, n ^ k1)`). Formats are NV2A codes (DXT1 `0x0C`, DXT3 `0x0E`, DXT5 `0x0F`, P8 `0x0B`,
...). `Manhunt HD Pack.exe` (`tools/hdpack/hdpack.cpp`) reads the Xbox RenderWare TXDs (platform 5) from the image,
pairs each with the PC TXD of the same place (platform 8/9: `modelsXBOX.txd`/`modelspc.txd`, `MAIN_EX`/`main_ep`, the
Xbox `levels/global/pictures` with the PC `pictures`), and writes the PC texture with all its mipmaps under the Xbox
texture's key. Checked against a texture dump of the first level: 278 of the 282 textures in use matched (the rest
are drawn by the game at run time).

## Testing
`MANHUNT_INPUT="10:ENTER,12:SPACE"` presses keys at given seconds (`src/app/keyboard.cpp`), for scripted runs. `MANHUNT_LIVE=<file>` reads "KEYS lx ly rx ry mousex mousey" from a
file at every poll, for playing a window that is not in front.

### Yellow on the shirt (`sdk-patches/0009`)

Cash is drawn twice: his own texture, then a layer of blood and dirt over it. At full health that layer is a clear 2x2 DXT1
image. A 2x2 image fills only the corner of its 4x4 block, and the rest of the block holds yellow. The console never samples
it, but a PC graphics card gets the whole block as a 4x4 image and showed it. The patch stretches the corner over the block.
