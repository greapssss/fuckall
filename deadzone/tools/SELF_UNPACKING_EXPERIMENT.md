# Self-unpacking code experiment

Branch: `experiment/self-unpacking-text`

This experiment tests the idea of storing executable code as a dictionary-compressed stream and restoring it at startup. It does not modify the game executable and does not yet create a runnable self-unpacking PE.

## Measured input

MSVC Win32 Release build:
- Original PE: 139,264 bytes.
- Raw `.text` section: 110,080 bytes.
- UPX best + LZMA output from the same CI run: 56,320 bytes.

## Lossless compression results

| Input | Method | Bytes |
|---|---|---:|
| `.text` | Custom LZSS back-references | 56,259 |
| `.text` | zlib level 9 | 46,409 |
| `.text` | LZMA2, 1 MiB dictionary | 41,137 |
| `.text` | x86 BCJ + LZMA2 | 39,123 |
| Whole PE | Custom LZSS | 78,860 |
| Whole PE | zlib level 9 | 65,696 |
| Whole PE | LZMA2 | 56,776 |
| Whole PE | LZMA2 plus 20-byte archive header | 56,796 |
| Whole PE | UPX best + LZMA | 56,320 |

The custom LZSS stream uses one flag byte for eight tokens. A match token stores a 12-bit backward distance and a 4-bit length. It is intentionally small and simple, not tuned to compete with mature codecs.

## Section-wise estimate

A second estimate compresses each PE section independently, applies x86 BCJ only to `.text`, and retains PE headers, inter-section gaps, and overlay bytes. It estimates a packed data container at **56,205 bytes** before adding any decompressor/bootstrap code.

That is only 115 bytes smaller than UPX's complete executable. The estimate includes section metadata but no executable loader. A real self-unpacking launcher or in-memory PE loader would need additional code, so this is not a practical size win yet.

## Windows Compression API benchmark

The Windows-native Compression API was also tested directly through `Cabinet.dll` on the Windows CI runner. The probe used buffer mode, compressed both the full PE and its `.text` section, then decompressed each result and compared every byte with the original.

| Input | Algorithm | Compressed bytes | Combined compress + round-trip time |
|---|---|---:|---:|
| Whole PE | MSZIP | 65,677 | 38.42 ms |
| Whole PE | XPRESS | 84,073 | 1.46 ms |
| Whole PE | XPRESS_HUFF | 75,647 | 2.08 ms |
| Whole PE | LZMS | 60,788 | 40.61 ms |
| `.text` | MSZIP | 46,571 | 17.73 ms |
| `.text` | XPRESS | 60,398 | 1.18 ms |
| `.text` | XPRESS_HUFF | 54,842 | 1.66 ms |
| `.text` | LZMS | 44,976 | 31.10 ms |

All eight Windows API round trips passed byte-for-byte. Timings are a single CI-run measurement and combine compression, decompression, and verification; they are indicative only, not a formal benchmark.

Windows LZMS produces a 60,788-byte whole-PE payload, **4,468 bytes larger than UPX's 56,320-byte executable**, before adding any custom launcher. It also takes substantially longer than XPRESS on this small input. The Windows API algorithms therefore do not currently provide a useful self-unpacking size advantage for this game.

The Windows Compression API is officially available from Windows 8 / Windows Server 2012 onward. LZMS is documented as most suitable for inputs larger than 2 MiB, whereas this executable is only about 136 KiB. See [Microsoft's algorithm guidance](https://learn.microsoft.com/en-us/windows/win32/cmpapi/using-the-compression-api) and [CreateCompressor requirements](https://learn.microsoft.com/en-us/windows/win32/api/compressapi/nf-compressapi-createcompressor).

## Integrity

Every tested codec was decompressed and compared byte-for-byte with its input. The CI probe reports PASS for all round trips. It also checks the custom DZT1 archive's source CRC32.

CI run: https://github.com/greapssss/fuckall/actions/runs/48728587660

## Conclusion / next decision

The concept is real: executable packers already do this class of work. UPX is effectively a mature implementation of the same broad idea, including its own runtime decompressor.

The measurements show:
- A code-aware x86 BCJ filter improves compression of machine code.
- A simple custom LZSS codec is substantially worse than LZMA2.
- Compressing the whole PE with generic LZMA2 does not beat UPX.
- Section-wise compression barely beats UPX's complete EXE before the loader is counted.

Do not add a custom runtime unpacker to the game on the strength of these results. It would likely increase final size and introduce loader/AV/compatibility risk. Continue only if a better code-aware format or a very small system-provided decompressor can create a meaningful margin. Keep all work on this branch; `main` is untouched.
