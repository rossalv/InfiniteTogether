# Signatures

Every byte signature the mod scans for, with its derivation. Verified against exe SHA-256
`BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4` (CL 29795) unless noted.
Re-verify after a patch with:

```powershell
python -I tools\recon\sigtest.py "C:\Program Files (x86)\Steam\steamapps\common\BioShock Infinite\Binaries\Win32\BioShockInfinite.exe"
```

A signature is accepted when **every** match decodes the same absolute operand, because inlined copies are expected. It is then validated structurally before use. If all signatures fail, the code falls back to a `.data` structural scan (`names.cpp` / `objects.cpp`).

| Name | Pattern | Operand | Resolves to | Matches | Derivation |
|---|---|---|---|---|---|
| GNames:FNameIsValid | `8B 0A 85 C9 78 ?? 3B 0D ?? ?? ?? ?? 7D ?? A1 ?? ?? ?? ?? 83 3C 88 00` | +15 (`A1` operand) | GNames, RVA 0x13001B0 | 1 | xref site RVA 0x1FA01E: `Index>=0 && Index<Names.Num() && Names(Index)` |
| GNames:FNameInit | `A1 ?? ?? ?? ?? 8B D0 8B 3D ?? ?? ?? ?? 89 1C 8D` | +9 (`8B 3D` operand) | GNames, RVA 0x13001B0 | 1 | xref site RVA 0x264266: Names array growth in FName::Init |
| GObjects:IndexCheck | `85 C9 78 ?? 3B 0D ?? ?? ?? ?? 7D ?? A1 ?? ?? ?? ?? 8B 04 88 F7 40 08` | +13 | GObjects, RVA 0x1311D54 | 13 (inlined) | xref site RVA 0x229EA3: index bounds check + ObjectFlags test |
| GObjects:ClearSlot | `83 3D ?? ?? ?? ?? 00 75 ?? A1 ?? ?? ?? ?? 6A 01 C7 04 88 00 00 00 00` | +10 | GObjects, RVA 0x1311D54 | 20 (inlined) | xref site RVA 0x234808: `GObjObjects(Index) = NULL` |

The DLL logs the raw xref sites of both globals on every start (`xref GNames …` lines), so new signatures can be derived quickly after a patch.

## Non-signature hooks
- `IDXGISwapChain::Present` / `ResizeBuffers`: vtable slots 8 / 13 read from a throwaway D3D11 swapchain. These live in dxgi.dll, not the game exe.
