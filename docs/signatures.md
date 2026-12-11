# Signatures

Every byte signature the mod scans for, with its derivation. Verified against exe SHA-256
`BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4` unless noted otherwise.

| Name | Section | Pattern | Derivation | Verified |
|---|---|---|---|---|
| *(none yet: Phase 2 adds GNames/GObjects)* | | | | |

Non-signature hooks:
- `IDXGISwapChain::Present` / `ResizeBuffers`: vtable slots 8 / 13 read from a throwaway D3D11 swapchain. These live in dxgi.dll, not the game exe.
