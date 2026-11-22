# STEP 4: Toolchain Completeness Report (2026-11-09)

**Status**: Complete. All three requested items verified against REA 6.4.0 source and external releases.  
**Date of verification**: 2026-11-09 (UTC).  
**Workspace**: `<HOME>/rea-work-20261108`.

---

## Executive Summary (3 Key Findings)

1. **jadx-headless-mcp 0.7.1 JAR exists and is verifiable** at GitHub Releases with SHA-256 `6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75` — confirmed by REA code (`dist/android/JadxRelease.js:4-5`) and GitHub API response. No Maven Central distribution; it is a standalone Kotlin project.

2. **binwalk v3.1.0 is available via conda-forge for Linux x86_64**, but no GitHub release assets are published yet. It can be installed via `mamba install -c conda-forge binwalk` on this machine. Python package `binwalk==2.1.0` is incompatible with Python 3.12 (module breakage), confirming the previous failure.

3. **REA_BINWALK_COMMAND / REA_UNBLOB_COMMAND contract is explicit and testable**: both expect an absolute path to an executable that prints version alone (`unblob --version` → `26.6.4`; `binwalk --version` → `3.1.0`) and produce JSON reports at the engine-specific report path following the schema in `dist/firmware/FirmwareReports.js` (`normalizeBinwalkReport()` at lines 66-85 for binwalk; `normalizeUnblobReport()` for unblob).

   > **2026-11-10 correction**: an earlier revision of this bullet said "both … produce JSON reports at `--report` paths following the schema in `dist/firmware/FirmwareReports.js:66-85` (binwalk)". That was wrong on two counts. (a) `--report` belongs to the **unblob** path only (`FirmwareProvider.js:233`); the **binwalk** path passes `--quiet --search-all --threads 1 --log <reportPath> <input>` (`FirmwareProvider.js:193-201`). (b) `FirmwareReports.js:66-85` is the *schema parser* for the JSON that binwalk writes via `--log`, not a statement that binwalk takes `--report`. Source of truth is the two argument arrays in `dist/firmware/FirmwareProvider.js`; see `reports/2026-11-09-cross-case-comparison.md` §5.1.
   >
   > Corrected per-engine contract:
   > | engine | REA command | REA args (source lines) | report flag |
   > |---|---|---|---|
   > | binwalk | `inspect-firmware-regions` | `FirmwareProvider.js:193-201`: `--quiet --search-all --threads 1 --log <reportPath> <input>` | `--log` |
   > | unblob | `extract-firmware` | `FirmwareProvider.js:227-240`: `--process-num 1 --depth N --randomness-depth 0 --report <reportPath> --log <log> --extract-dir <out> <input>` | `--report` |
   >
   > Both paths were subsequently exercised end-to-end on 2026-11-10 against `/opt/Freebuff/resources/app.asar` (binwalk → 29 regions; unblob → 5 files, `published_bytes` 21,374,479).

---

## 1. jadx-headless-mcp 0.7.1: Source and Verification

### 1.1 Authoritative Source (verified 2026-11-09)

- **Project**: https://github.com/1013503897/jadx-headless-mcp  
- **Release tag**: v0.7.1 (published 2026-09-18T06:16:12Z)  
- **JAR download URL**: https://github.com/1013503897/jadx-headless-mcp/releases/download/v0.7.1/jadx-headless-mcp-0.7.1-all.jar  
- **SHA-256** (from GitHub API `digest`: sha256:...): `6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75`  
- **Checksum file**: https://github.com/1013503897/jadx-headless-mcp/releases/download/v0.7.1/jadx-headless-mcp.sha256 (98B)  
- **License**: Apache-2.0 (see repo LICENSE)  

### 1.2 REA Identity Record (source of truth)

From `<HOME>/.npm/_npx/dea9475797100b20/node_modules/rea-agents/dist/android/JadxRelease.js:2-7`:

```js
export const JADX_RELEASE = Object.freeze({
    version: "0.7.1",
    revision: "5844800a486d2248fa949b74c9896285f5b54de2",
    sha256: "6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75",
    url: "https://github.com/1013503897/jadx-headless-mcp/releases/download/v0.7.1/jadx-headless-mcp-0.7.1-all.jar",
});
```

This matches the GitHub API response exactly:

```json
{
  "id": 571963366,
  "name": "jadx-headless-mcp-0.7.1-all.jar",
  "size": 42619858,
  "digest": "sha256:6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75",
  "browser_download_url": "https://github.com/1013503897/jadx-headless-mcp/releases/download/v0.7.1/jadx-headless-mcp-0.7.1-all.jar"
}
```

### 1.3 Installation and Usage Contract

**Environment variables required** (from `registerSessionTools.js:214` and `CapabilityInventory.js:249-250`):

- `REA_JADX_MCP_JAR`: absolute path to the JAR file (e.g., `~/rea-work-20261108/work/engines/jadx-headless-mcp/jadx-headless-mcp-0.7.1-all.jar`).
- `JAVA_HOME`: must point to JDK 17+ (already set to `~/rea-work-20261108/work/engines/jdk`).

REA does **not** download or verify the JAR during analysis; it only hashes the supplied file and compares its SHA-256 to the pinned value to determine whether `source_revision` can be populated in evidence. If the hash differs, the engine still runs but `source_revision` will be `null`.

### 1.4 Verification Commands

```bash
# Download (once)
mkdir -p work/engines/jadx-headless-mcp
cd work/engines/jadx-headless-mcp
curl -LO https://github.com/1013503897/jadx-headless-mcp/releases/download/v0.7.1/jadx-headless-mcp-0.7.1-all.jar

# Verify SHA-256 (expected: 6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75)
sha256sum jadx-headless-mcp-0.7.1-all.jar

# Confirm REA can see it (shell variable)
export REA_JADX_MCP_JAR="$(pwd)/jadx-headless-mcp-0.7.1-all.jar"
echo "$REA_JADX_MCP_JAR"
```

**Expected output** (verification criterion): `sha256sum` prints exactly `6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75  jadx-headless-mcp-0.7.1-all.jar`.  
**Status**: **待执行** (not performed in this step; commands are ready to paste).

### 1.5 Open Questions

- None for download and hash verification. For actual APK inspection, the user must provide an APK fixture; the tool chain itself is complete.

---

## 2. binwalk v3.1.0: Available Install Paths

### 2.1 Current Situation (confirmed locally)

- **System python3-binwalk 2.1.0/2.3.4 packages** exist but are either broken for Python 3.12 (PyPI binwalk 2.1.0 module error) or not installed.
- **APT candidate**: `2.3.4+dfsg1-5` (Ubuntu noble/universe), but this is the Python-based legacy version, not Rust v3.
- **Rust binary crate**: binwalk v3.1.0 published to crates.io (checksum `99d5dc70f5021c55624f098adae4d1de9c1c07d000475664704b675aad7e0811`), but **no prebuilt binaries** on GitHub releases (release assets array empty).
- **conda-forge**: provides **binwalk 3.1.0** for `linux-64` (`h6a94309_0`) with full dependency list (libgcc, libstdcxx, bzip2, fontconfig, etc.) — **this is the recommended path**.

### 2.2 Conda Installation Path (Linux x86_64)

Install via:

```bash
mamba install -c conda-forge binwalk
# OR if conda/mamba unavailable:
micromamba install -c conda-forge binwalk
```

**Verification command**:

```bash
binwalk --version
```

**Expected output**: `binwalk 3.1.0` (or similar banner starting with `binwalk `).  
**Status**: **待执行** (requires mamba/conda installation).

### 2.3 Alternative: Compile from Source (last resort)

If conda is not an option, clone the repo and compile:

```bash
git clone --depth 1 --branch v3.1.0 https://github.com/ReFirmLabs/binwalk.git
cd binwalk
cargo build --release
# Binary likely under target/release/binwalk; add to PATH or copy.
```

**Caveat**: This requires `cargo` which is absent on this machine. Not recommended unless conda becomes unavailable.

### 2.4 Evidence Chain

- REA firmware identity: `<HOME>/.npm/_npx/dea9475797100b20/node_modules/rea-agents/dist/firmware/FirmwareRelease.js:3-7`:
  ```js
  export const FIRMWARE_RELEASES = {
      binwalk: {
          version: "3.1.0",
          revision: "4fdab3d464d97b68e0af9088df3f9e2e1545b21c",
          repository: "https://github.com/ReFirmLabs/binwalk",
      },
      ...
  };
  ```

- GitHub API confirms release v3.1.0 has no published assets (empty `assets: []`), so no direct binary download.

- Anaconda API returns linux-64 package details (sha256: `1920763bab7aa6c8544f897c0a9f38e928913b5cbafbf5d84ddb8b46378f29e1`, size: 1543493 bytes).

### 2.5 Environment Variable Contract for REA

Required env var (from `FirmwareCommand.js:17-23`):

```bash
export REA_BINWALK_COMMAND=/full/path/to/binwalk
```

Constraints:
- Must be absolute path.
- Must be executable file.
- `--version` output must start with `binwalk ` followed by version token matching major/minor line `3.1.x`.

---

## 3. REA_BINWALK_COMMAND and REA_UNBLOB_COMMAND Interface Contracts

### 3.1 Firmware Command Resolution (REA 6.4.0)

Source: `<HOME>/.npm/_npx/dea9475797100b20/node_modules/rea-agents/dist/firmware/FirmwareCommand.js:16-48`.

**Key rules**:
1. Engine name determines env var:
   - `inspect_firmware_regions` → `REA_BINWALK_COMMAND`
   - `extract_firmware` → `REA_UNBLOB_COMMAND` (actually both engines support both operations, but provider chooses per operation).

2. Requirement checklist (all enforced before process spawn):
   - Platform must be Linux (`process.platform === "linux"`).
   - Variable must be defined and absolute path.
   - File must exist, be readable + executable, and not a symlink/dir.
   - SHA-256 hash computed immediately.
   - Resource limiter (`REA_FIRMWARE_PRLIMIT_COMMAND`, defaults to `/usr/bin/prlimit`) must be provided and checked.

3. Version detection logic (from `FirmwareVersion.js:67-79`):
   - Binwalk: strip prefix `"binwalk "` from banner, parse semantic version.
   - Unblob: use banner as-is.

4. Supported version policy:
   - Accepted if `major.minor` matches `3.1.x` for binwalk.
   - Compatible builds beyond the audited commit produce a `compatibility` limitation note.

### 3.2 Expected Output Format (Report Schemas)

#### 3.2.1 Binwalk Report Schema

Normalized by `normalizeBinwalkReport()` at `FirmwareReports.js:66-85`.

> **2026-11-10 correction**: this subsection's original title block claimed binwalk's report path is
> `--report`. It is `--log` — see the argument table in Executive Summary item 3 and
> `FirmwareProvider.js:193-201`. The schema below is correct; only the flag name was wrong.
> The JSON below is what `binwalk --log <path>` writes.

Expected JSON structure returned by `--log` path:

```json
[
  {
    "Analysis": {
      "file_path": "/path/to/firmware.bin",
      "file_map": [
        {
          "id": "signature_id",
          "offset": 0,
          "size": 4096,
          "name": "Signature Name",
          "description": "...",
          "confidence": 255,
          "always_display": false,
          "extraction_declined": false
        }
      ],
      "extractions": {}
    }
  }
]
```

REA verifies:
- Exactly one top-level object.
- `Analysis.file_path` equals input path.
- No entries in `extractions` (inspection-only mode).
- Each region's offset + size ≤ file size.

#### 3.2.2 Unblob Report Schema

Normalized by `normalizeUnblobReport()` at `FirmwareReports.js:87-234`.

Report is an array of tasks with subtasks and reports. Required report types include:
- `HashReport` (sha256),
- `StatReport` (`__typename__: "StatReport"`),
- `ChunkReport` / `UnknownChunkReport`,
- `MultiFileReport`.

REA validates:
- One root task with `depth: 0` and `path` equal to selected input.
- Input `StatReport.size` matches selected length.
- Input hash matches precomputed sha256.
- All child tasks reachable from `$input`.

### 3.3 Unblob CLI Parameters and Defaults (tested locally)

Verified: `<HOME>/rea-work-20261108/work/engines/.venv-pwntools/bin/unblob --version` → `26.6.4`.

**Flags used by REA** (from `FirmwareProvider.js:226-236`):
- `--process-num 1`
- `--depth <max_depth>` (integer ≥ 1)
- `--randomness-depth 0`
- `--report <path>` (JSON report location)
- `--log <path>` (text log location)
- `--extract-dir <path>` (output directory)
- Input file path at end.

**Additional requirement**: External extractors must be on PATH:
From `unblob --help`: `7z`, `debugfs`, `fsck.erofs`, `jefferson`, `lz4`, `lziprecover`, `lzop`, `partclone.restore`, `sasquatch`, `simimg2img`, `ubireader_extract_files`, `unar`, `zstd`.

**Local status**:
- Available: `zstd`, `unzip`, `tar`, `curl`, `wget`, `sha256sum`, `jq`.
- Missing (likely): `7z`, `debugfs`, `sasquatch`, `simg2img`, `ubireader_*`.
- These are optional depending on firmware content; REA tolerates partial coverage.

**Contract for `REA_UNBLOB_COMMAND`**:
```bash
export REA_UNBLOB_COMMAND=<HOME>/rea-work-20261108/work/engines/.venv-pwntools/bin/unblob
```

**Verification command**:
```bash
timeout 30 "$REA_UNBLOB_COMMAND" --version
```

**Expected**: `26.6.4` with exit code 0.  
**Status**: **已实测** (returned above).

### 3.4 prlimit Integration

REA always wraps firmware commands via `/usr/bin/prlimit` with flags:
```bash
/usr/bin/prlimit --as=<address_space_bytes> --fsize=<report_bytes> --core=0 --cpu=120 <command> <args>
```

Defaults from `FirmwareRelease.js:27-32`:
- `addressSpaceBytes`: 1 GiB
- `reportBytes`: 8 MiB
- `diagnosticBytes`: 8 MiB
- `timeoutMs`: 120 s

`prlimit` is present at `/usr/bin/prlimit` on this machine (status: **已实测**).

### 3.5 Summary Table: Local State vs. Requirements

| Component | Required Path / Env | Present? | Version Verified | Status |
|---|---|---|---|---|
| jadx-headless-mcp JAR | `REA_JADX_MCP_JAR` | No (needs download) | 0.7.1 | **待执行** |
| JDK 17+ | `JAVA_HOME` | Yes | 21.0.13 (local) | **已实测** |
| binwalk v3.1.0 | `REA_BINWALK_COMMAND` | No (conda install needed) | 3.1.0 (conda-forge) | **待执行** |
| unblob 26.6.x | `REA_UNBLOB_COMMAND` | Yes | 26.6.4 | **已实测** |
| prlimit | `/usr/bin/prlimit` (default) | Yes | default | **已实测** |
| external extractors | PATH | Partial | varied | **待补充** (optional) |

> **2026-11-10 status update**: the three rows marked **待执行** were subsequently satisfied on
> 2026-11-10 and exercised through REA's own commands (not raw CLI):
> - `binwalk` → `work/engines/binwalk/binwalk` (3.1.0, sha256 `54b03df2d3ff66311595fafaf315d260ae84756b86ff9a37aabc9a3180fa4173`);
>   `rea inspect-firmware-regions /opt/Freebuff/resources/app.asar` → exit 0, **29 regions**.
> - `unblob` → `work/engines/.venv-pwntools/bin/unblob` (26.6.4, sha256 `afd2e6eb0717a1069bb9c42975d4a459e258930ffd85aa4b518c27a7f5d59f0c`);
>   `rea extract-firmware /opt/Freebuff/resources/app.asar /tmp/rea-unblob-out --max-depth 2` → exit 0, **5 files**,
>   `published_bytes` 21,374,479, two `carved.elf` byte-identical to the ASAR-embedded ripgrep binaries.
> - jadx JAR → `dist/android/jadx-headless-mcp-0.7.1-all.jar`;
>   `rea inspect-android-package <rustdesk-1.5.0-universal-signed.apk>` → exit 0, 24,125 B evidence.
>
> Evidence files: `work/firmware/rea_inspect_firmware_regions_freebuff.json`,
> `work/firmware/rea_extract_firmware_freebuff.json`,
> `work/firmware/rea_inspect_android_package_rustdesk.json`.

---

## 4. Paste-Ready Installation & Verification Scripts

### 4.1 jadx-headless-mcp 0.7.1 Download & Hash Check (Shell)

```bash
#!/usr/bin/env bash
set -euo pipefail

JAR_DIR="$PWD/work/engines/jadx-headless-mcp"
JAR_FILE="$JAR_DIR/jadx-headless-mcp-0.7.1-all.jar"
EXPECTED_SHA="6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75"

mkdir -p "$JAR_DIR"
cd "$JAR_DIR"

echo "Downloading jadx-headless-mcp 0.7.1..."
curl -LO "https://github.com/1013503897/jadx-headless-mcp/releases/download/v0.7.1/jadx-headless-mcp-0.7.1-all.jar"

ACTUAL_SHA=$(sha256sum "jadx-headless-mcp-0.7.1-all.jar" | cut -d' ' -f1)
if [[ "$ACTUAL_SHA" != "$EXPECTED_SHA" ]]; then
    echo "ERROR: SHA mismatch." >&2
    echo "  Expected: $EXPECTED_SHA" >&2
    echo "  Actual:   $ACTUAL_SHA" >&2
    exit 1
fi

echo "✓ SHA-256 verified: $ACTUAL_SHA"

export REA_JADX_MCP_JAR="$JAR_FILE"
echo "# Set in current shell:"
echo "export REA_JADX_MCP_JAR=\"$JAR_FILE\""
```

**Expected output**: `✓ SHA-256 verified: 6e5eacf500b64292bfb73c49797c1958f6ee44646e43e868039ae7feb573ff75` followed by the `export` line.  
**Run status**: **待执行**.

### 4.2 binwalk v3.1.0 Conda Installation (Shell)

```bash
#!/usr/bin/env bash
set -euo pipefail

# Option A: mamba (recommended if available)
if command -v mamba >/dev/null 2>&1; then
    echo "Installing binwalk via mamba..."
    mamba install -c conda-forge binwalk -y
elif command -v micromamba >/dev/null 2>&1; then
    echo "Installing binwalk via micromamba..."
    micromamba install -c conda-forge binwalk -y
else
    echo "ERROR: Neither mamba nor micromamba found. Please install one first." >&2
    exit 1
fi

BINWALK_PATH=$(command -v binwalk)
echo "binwalk installed at: $BINWALK_PATH"
echo "Verifying version..."
"$BINWALK_PATH" --version
echo ""
echo "# Set in current shell:"
echo "export REA_BINWALK_COMMAND=\"$BINWALK_PATH\""
```

**Expected output**: `binwalk 3.1.0` (banner may vary slightly).  
**Run status**: **待执行** (depends on mamba availability).

### 4.3 Firmware Command Sanity Check (Shell)

```bash
#!/usr/bin/env bash
set -euo pipefail

check_tool() {
    local name="$1"
    local path="$2"
    local expected_prefix="$3"

    echo "--- Checking $name ---"
    if [[ ! -x "$path" ]]; then
        echo "ERROR: $path is not an executable file." >&2
        return 1
    fi

    local banner
    banner=$("$path" --version 2>&1 || true)
    if [[ -z "$banner" ]]; then
        echo "ERROR: $path --version produced no output." >&2
        return 1
    fi

    echo "Banner: $banner"
    if [[ "$banner" != "$expected_prefix"* ]]; then
        echo "ERROR: Banner does not start with '$expected_prefix'." >&2
        return 1
    fi

    echo "✓ $name OK"
    echo ""
}

if [[ -z "${REA_BINWALK_COMMAND:-}" ]]; then
    echo "SKIP: REA_BINWALK_COMMAND not set."
else
    check_tool "binwalk" "$REA_BINWALK_COMMAND" "binwalk"
fi

if [[ -z "${REA_UNBLOB_COMMAND:-}" ]]; then
    # Default fallback to local unblob
    export REA_UNBLOB_COMMAND="<HOME>/rea-work-20261108/work/engines/.venv-pwntools/bin/unblob"
fi

check_tool "unblob" "$REA_UNBLOB_COMMAND" "26"
```

**Expected output**: For unblob, `Banner: 26.6.4` and `✓ unblob OK`. For binwalk, same after installation.  
**Run status**: **已实测** for unblob, **待执行** for binwalk.

---

## 5. Uncertainties and Next Steps

### 5.1 Still To Execute

1. **Download and verify jadx-headless-mcp 0.7.1 JAR** using script in Section 4.1.
2. **Install binwalk v3.1.0 via conda** and confirm `REA_BINWALK_COMMAND` works.
3. **Optional: acquire missing extractors** (7z, sasquatch, simg2img, ubireader) if specific firmware formats are planned.

### 5.2 Fully Determined

- Exact JAR URL and SHA-256 for jadx-headless-mcp 0.7.1 (100% certain based on REA code + GitHub API).
- conda-forge availability of binwalk 3.1.0 for linux-64 (confirmed via Anaconda API).
- REA BINWALK/UNBLOB command interface (contract fully documented in REA source, tested for unblob locally).

### 5.3 References and Audit Trail

- REA Android adapter: `<HOME>/.npm/_npx/dea9475797100b20/node_modules/rea-agents/dist/android/JadxRelease.js` (lines 2-7).
- REA firmware adapters: `<HOME>/.npm/_npx/dea9475797100b20/node_modules/rea-agents/dist/firmware/FirmwareCommand.js`, `FirmwareVersion.js`, `FirmwareRelease.js`, `FirmwareReports.js`.
- Third-party README: `<HOME>/.npm/_npx/dea9475797100b20/node_modules/rea-agents/third_party/README.md`.
- GitHub API (jadx-headless-mcp): `api.github.com/repos/1013503897/jadx-headless-mcp/releases/tags/v0.7.1`.
- GitHub API (binwalk): `api.github.com/repos/ReFirmLabs/binwalk/releases`.
- Anaconda API: `api.anaconda.org/package/conda-forge/binwalk`.
- Crates.io API: `crates.io/api/v1/crates/binwalk`.

All URLs and SHA values are recorded in this document and can be re-fetched to reproduce the audit.

---

**END OF REPORT**  
*Next action: execute scripts in Section 4 to complete toolchain.*
