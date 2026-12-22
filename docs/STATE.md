# VTX-3 state blob

The state blob (SPEC §4.7, R-D1) is what the plugin hands the host (`getStateInformation`), what the
standalone writes to `state.bin` (R-D2) and what the web build stores under the IndexedDB key `current`
(R-D3). One blob holds one instance's complete saved state. It is produced by `vtx3::encodeState` and read by
`vtx3::decodeState` (`core/include/vtx3/state_codec.h`, `core/panel/state_codec.cpp`); the platforms only move
the bytes (`Instrument::saveState` / `loadState`).

## Layout, version 2

All integers are little-endian. Offsets are in bytes.

| Offset | Size | Field | Notes |
| --- | --- | --- | --- |
| 0 | 4 | magic | ASCII `VTX3` (`56 54 58 33`) |
| 4 | 2 | version | u16, `2` |
| 6 | 4 | prefix length | u32, the number of bytes of the version-1 fields that follow: **2827** |
| 10 | 1 | current slot | u8, 1–64 |
| 11 | 1 | EDITED | u8, 1 EDITED / 0 CLEAN (R-P2) |
| 12 | 43 | panel state | one registration record (below): the panel state and its name |
| 55 | 64 × 43 | bank | slots 1 … 64, one registration record each |
| 2807 | 15 × 2 | settings | i16 each, in this order: Volume, Tune, Upper receive channel (0 = ALL), Lower receive channel, Mode (0 Single / 1 Dual), Rotary output (0 Mono / 1 Stereo), Computer keyboard play (0/1), Zoom (0 = Fit, else 50–200), last desktop window scale (per mille, 0 = no window opened yet, else 500–2000), the six service trims as integer multiples of their step: low rotor slow rate (0.01 Hz, 20–200), high rotor slow rate (0.01 Hz, 20–200), low rotor depth (%, 0–200), high rotor depth (%, 0–200), high rotor AM depth (%, 0–100), drawbar law (0.1 dB/step, 20–40) |
| 2837 | 4 | version-2 length | u32, the number of bytes of the version-2 fields that follow: **2** |
| 2841 | 2 | Top filters | i16, 0 Original / 1 Gentle (R-E4a) |
| 2843 | 4 | CRC32 | u32, CRC-32 (IEEE 802.3: reflected polynomial `0xEDB88320`, initial value and final XOR `0xFFFFFFFF`) of every byte before it |

A version-2 blob is exactly **2847** bytes. A version-1 blob (written before SPEC v1.8) has version `1`, ends after
the prefix with its CRC32 at offset 2837 and is exactly **2841** bytes; it loads completely, with Top filters on
Original.

**Registration record** (43 bytes): the 30 registration fields of §4.1 as u8 in §4.1 order (U1–U9, US,
L1–L9, LS, P4, P3, PV, PD, KC, OD, BA, TR, RO, RF), then the name length (u8, 0–12), then 12 name bytes
(ASCII 0x20–0x7E, no trailing spaces, zero-padded after the name).

Not saved (§4.2, §4.7): Expression (127 at every start and after `prepare`), notices, status messages, held
keys, the CC64 state and all UI-only state. Audio/MIDI device choices live in JUCE's standalone properties
file and in the IndexedDB key `devices` (§4.4), not in the blob.

## Later versions

The version-1 fields are a prefix that later versions only append to: a version-N blob (N > 1) is

```
magic | version N | prefix length (2827) | the version-1 fields | u32 length + fields added by version 2 | … by version N | CRC32
```

The prefix length lets a version-1 reader find the end of the version-1 fields without knowing what follows;
every later version keeps it at 2827 and appends its own fields after those of the version before, preceded by their
length. A reader loads the fields of the versions it knows, ignores the rest and raises no notice (§4.7).

## Reading rules

In this order:

1. Zero-length blob (a new plugin instance): first-run state (R-D4), no notice.
2. Shorter than 14 bytes, or longer than `StateBlob::kCapacity` (64 KiB): corrupt.
3. The CRC is checked over the whole blob first (every byte before the last four): a mismatch is corrupt.
4. Magic other than `VTX3`: corrupt. Version 0: corrupt.
5. Prefix length other than 2827, or a blob too short to hold the prefix and the CRC (truncation): corrupt.
   A version-1 blob must end exactly after the prefix and the CRC, a version-2 blob exactly after its version-2
   fields (length 2) and the CRC.
6. Fields: a value outside its range reads as its INIT value (§4.1) or default (§4.2, §4.4) — registration
   fields as the §4.1 INIT column, a current slot outside 1–64 as 1, an EDITED byte other than 0/1 as CLEAN,
   a setting or trim outside its range or step as its default. A name length above 12 reads as the name
   `INIT`; name bytes are normalised as every incoming name (§4.3).

Corrupt (bad magic, CRC, truncation, version 0): the blob is discarded, the core starts from the first-run
state and raises the notice "State was reset." (the standalone also renames the file to `state.bad`, F-1).

First-run state (R-D4): the default bank (§15.3, embedded from `banks/vtx3-default.vtx3bank`), slot 1 loaded,
CLEAN, Volume 100, Tune 64, receive channels ALL / 2, Single, Mono, Top filters Original, computer keyboard play on (standalone,
web) / off (plugin), Zoom Fit, no window scale, default trims.
