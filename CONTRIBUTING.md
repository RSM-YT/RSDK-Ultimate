# Contributing

Thank you for contributing to RSDK Ultimate.

## Before contributing

- Do not add game assets, ROMs, RSDK archives, private keys, credentials, or proprietary SDK binaries.
- Public builds must keep `RETRO_DISABLE_PLUS=ON` for distribution.
- Keep changes focused and preserve the existing license terms in `LICENSE.md`.
- Test source changes with CMake and the smallest relevant platform build.

## Building

Clone with submodules:

```text
git clone --recursive https://github.com/prodnw/rsdkv4-plus.git
```

Use the build instructions in `README.md`.

## Pull requests

- Describe the behavior changed and how to reproduce or test it.
- Include platform/build details for platform-specific changes.
- Do not include generated build output or local IDE configuration.
- If a change introduces an external dependency or SDK, document its setup and licensing requirements.
