# Firmware 14.23 build report

This records a working community build of the `leonida-menu` branch, based on
`6c100baca2999da0aec32ab80a472b5f37bad4f3`. It is not a claim of firmware 14.42
support or a fix for retail executable-memory reads on that firmware.

## SDK selection

The loader was rebuilt with payload SDK **0.50-dfcd88c5**, the dependency pinned by
[Overdrive's firmware-14 SDK update](https://github.com/MyLuxy/overdrive/commit/71102faabf9d71fd2adb32de8d55cb8405f788fa).
The firmware startup support is provided by that SDK, separately from the C++
changes in this branch. No new firmware offsets are supplied here.

Download the [pinned SDK archive](https://github.com/MyLuxy/overdrive-deps/releases/download/payload-sdk-dfcd88c5/sdk-0.50-dfcd88c5.zip)
and verify its SHA-256 before extracting:

```text
523c315edfd47edbd8d96c50f144cb056406182a14b0efd588a301384a958f77
```

Use a fresh extraction directory so that an older SDK cannot remain on the build
path. On Linux with LLVM 18 and Python 3 installed:

```sh
export PS5_PAYLOAD_SDK=/absolute/path/to/ps5-payload-sdk
export PATH=/usr/lib/llvm-18/bin:"$PATH"
make release CXX_CORE=clang++-18 LD_CORE=ld.lld-18 \
    OBJCOPY=llvm-objcopy-18 NM=llvm-nm-18
make check CXX_CORE=clang++-18 CXX_TEST=clang++-18 \
    LD_CORE=ld.lld-18 OBJCOPY=llvm-objcopy-18 NM=llvm-nm-18 TIDY=clang-tidy-18
```

`make check` additionally requires `clang-format` and `ruff`. The release ELF is
written to `build/release/`. Building does not deploy or launch it.

## Source changes

- Share native-call argument structures between production wrappers and their
  test doubles. Preserve the existing game layout assertions and fields.
- Match scalar, pointer, enum and by-value arguments in fake functions to the
  production function-pointer signatures. This avoids undefined calls detected
  by Clang's function-type sanitizer; sanitizers remain enabled.
- Initialize fixtures explicitly and check lock acquisition/release in the radio
  and map-marker tests, so a full test run does not depend on previous fixtures.
- Release the temporary graphics value read by `gfx::Object::number`, including
  unexpected reference-counted values. Cover that ownership path with a test.

## Hardware evidence and limits

The user reported the full trainer loading and operating on a PS5 running
firmware **14.23**, with title **PPSA38500**, version **01.002.001**, in Story Mode.
This is a user-reported working configuration, not independent verification of
all trainer options or a reliability measurement. The previously tested ELF had
SHA-256 `3b4c70bbcdaa20be118c8969a1d086aa68978de735b520979b9fe7063600cfa2`.
A rebuild can differ because its embedded commit identity changes.

Firmware 14.42, game version 01.003.001 and retail/XOM access are not validated by
this report. The original Leonida 0.7.1 loader is not part of this contribution.

## Host validation

The isolated contribution checkout passes 288 base tests, 37 loader tests, 461
trainer tests and 11 Python-tool tests, with ASan and UBSan enabled and no
suppressions. Documentation examples compile, the release ELF builds, and Ruff
checks pass. All changed C++ files pass clang-format 18.

The complete `make check` target is not green with LLVM 18 on the upstream base:
three unchanged formatting findings occur in `base/loader/src/main.cpp`,
`base/tests/core/test_settings.cpp` and `menu/pages/teleport/area_names.cpp`.
Static analysis also reports existing findings in `base/core/include/core/atomic.hpp`,
`base/include/ol/scheduler.hpp` and `menu/common/parts.cpp`. These were reproduced
on untouched commit `6c100ba`; this contribution does not suppress the checks.
