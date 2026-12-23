# PHOSPHOR / Christmas Magic 2026 — Firmware update & recovery

**Revision:** Christmas-2026-RC1 · `v2.0.3-126-g7134d85` · ESP32-S3-Touch-LCD-3.49 V2 (Rev1.1), Case A

This guide is for the Wavy prepared for Robin. The normal route is a **partial update**, not a factory reset. Read the whole procedure before connecting the device. Do not mix instructions from another board, firmware release or video tutorial. No Arduino IDE, compiler or source checkout is required.

> **Important security limitation:** This is the ordinary-storage personal Christmas build, not a protected or enrolled build. Wi-Fi profiles and appointments are not encrypted at rest; the local web interface uses trusted-network HTTP, not HTTPS. Secure Boot and flash encryption are off. Use an isolated guest network with disposable credentials and avoid sensitive appointments. A screen lock only prevents accidental local input. Keep all backups private. Do not use these instructions on an enrolled, secured or otherwise modified device.

## 1. Prepare Windows

Extract the distribution ZIP into your Windows user profile folder. In File Explorer, enter `%USERPROFILE%` in the address bar. You should see a `Wavy` directory containing `START.html`, `Firmware`, `Manual` and `Update`. Avoid `Wavy\Wavy`. Preserve any old distribution separately. Backups will live outside it, in `%USERPROFILE%\WavyBackups`.

Open **Windows PowerShell** from the Start menu (ordinary user account, not Administrator). If Python is missing, install a supported Windows Python 3 release from python.org, making sure the `python` command is available, then reopen PowerShell. Use these commands individually and check each result before proceeding.

```powershell
python --version
python -m pip install esptool==5.7.0
python -m esptool version
```

The final command must show esptool **5.7.0**. If Python opens the Store, repair the Python installation or PATH and reopen PowerShell. If pip fails, stop and resolve installation first. The installation needs Internet; all subsequent local verification and USB update steps can be offline.

```powershell
$wavy = Join-Path $env:USERPROFILE 'Wavy'
$fw = Join-Path $wavy 'Firmware'
Set-Location $wavy
Get-ChildItem -LiteralPath $fw
```

Keep the same PowerShell window open throughout. Variables beginning with `$` belong to this session. A fresh window requires redefining them. Close serial monitors and other USB programming tools. Charge Wavy, keep it on reliable USB power, and use a known USB-C **data** cable connected directly to the PC.

## 2. Identify Wavy's COM port

Connect Wavy normally, without opening the case or holding buttons. Run:

```powershell
[System.IO.Ports.SerialPort]::GetPortNames()
```

Disconnect Wavy; run the same command. Reconnect it normally; run it again. The port that disappears and returns belongs to Wavy. Example: `COM3 COM7`, then `COM3`, then `COM3 COM7` means COM7. Your number may differ.

```powershell
$port = Read-Host 'Enter the COM port that disappeared and returned (e.g. COM7)'
if ($port -notmatch '^COM[1-9][0-9]*$') { throw 'Invalid COM port' }
```

If no port changes, try another data cable or USB socket, check Device Manager and wait for enumeration. Do not select an unrelated COM port. esptool handles automatic entry into download mode. `--after no-reset` leaves the device in the programming session after an operation; it does **not** disable the normal automatic connection reset. Do not add `--before no-reset`.

## 3. Read-only hardware and security checks

```powershell
python -m esptool --chip esp32s3 --port $port --after no-reset flash-id
if ($LASTEXITCODE -ne 0) { throw 'Hardware identification failed' }
python -m esptool --chip esp32s3 --port $port --no-stub --after no-reset get-security-info
if ($LASTEXITCODE -ne 0) { throw 'Security inspection failed' }
python -m espefuse --chip esp32s3 --port $port --after no-reset summary SECURE_BOOT_EN SPI_BOOT_CRYPT_CNT SECURE_VERSION DIS_DOWNLOAD_MODE ENABLE_SECURITY_DOWNLOAD DIS_USB_SERIAL_JTAG DIS_USB_SERIAL_JTAG_DOWNLOAD_MODE KEY_PURPOSE_0 KEY_PURPOSE_1 KEY_PURPOSE_2 KEY_PURPOSE_3 KEY_PURPOSE_4 KEY_PURPOSE_5
if ($LASTEXITCODE -ne 0) { throw 'Read-only eFuse inspection failed' }
```

Expect **ESP32-S3**, revision **v0.2**, flash detected as **16 MB** (16,777,216 bytes), embedded 8 MiB PSRAM where the identification reports it, and USB Serial/JTAG. Check the physical board/case identification against Rev1.1/V2 and Case A without dismantling the unit. Note the chip MAC printed during identification privately so you can recognize this same unit during a recovery.

The security report must establish Secure Boot disabled, flash encryption disabled, normal/open download mode, no secure-version/anti-rollback requirement, and no provisioned security keys (all six key purposes zero/USER, not HMAC or secure-boot keys). In the named eFuse summary, SECURE_BOOT_EN, DIS_DOWNLOAD_MODE, ENABLE_SECURITY_DOWNLOAD, DIS_USB_SERIAL_JTAG and DIS_USB_SERIAL_JTAG_DOWNLOAD_MODE must be false, SPI_BOOT_CRYPT_CNT and SECURE_VERSION must be zero, and all six KEY_PURPOSE values must be USER/zero. This is a read-only summary of explicitly named configuration fields, not a key dump or a provisioning instruction. The known ordinary-storage firmware/layout is also required in section 6. This release is for an **unenrolled** board only. If any protection is enabled, the report is incomplete, a key purpose is unfamiliar, the hardware differs or you cannot establish the history of the device, **stop and contact Alex**. Do not try to change eFuses, unlock security, force writes or downgrade firmware. A subsequent protected configuration can make old backups incompatible.

## 4. Make and independently verify a full backup

This is mandatory for normal update, full installation and recovery. The backup holds every byte in the device's flash, including settings, Wi-Fi credentials, appointments, firmware and possibly deleted data. It does not include SD contents or irreversible eFuse state. Copy important SD files separately after safely ejecting the card. Do not share or upload a device backup. Keep it on a protected local disk.

```powershell
$backup = Join-Path (Join-Path $env:USERPROFILE 'WavyBackups') ('Wavy-pre-update-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $backup -ErrorAction Stop
```

Read twice at the established 921600 baud. Do not power off, unplug or operate the device between reads.

```powershell
python -m esptool --chip esp32s3 --port $port --baud 921600 --after no-reset read-flash 0x000000 0x1000000 "$backup\flash-full.bin"
if ($LASTEXITCODE -ne 0) { throw 'Backup read failed' }
python -m esptool --chip esp32s3 --port $port --baud 921600 --after no-reset read-flash 0x000000 0x1000000 "$backup\flash-verify.bin"
if ($LASTEXITCODE -ne 0) { throw 'Independent read failed' }
```

Check lengths and SHA-256 (a fingerprint of the entire file):

```powershell
$a = Get-Item -LiteralPath "$backup\flash-full.bin" -ErrorAction Stop
$b = Get-Item -LiteralPath "$backup\flash-verify.bin" -ErrorAction Stop
if ($a.Length -ne 16777216 -or $b.Length -ne 16777216) { throw 'Incorrect backup size: STOP' }
$hashA = (Get-FileHash -Algorithm SHA256 -LiteralPath $a.FullName).Hash
$hashB = (Get-FileHash -Algorithm SHA256 -LiteralPath $b.FullName).Hash
if ($hashA -ne $hashB) { throw 'Backup hashes differ: STOP' }
$hashA | Set-Content -LiteralPath "$backup\backup.sha256" -Encoding ascii
Write-Host "Verified backup: $backup"
Write-Host "SHA-256: $hashA"
```

Proceed only when both sizes are exactly 16,777,216 and hashes match. Keep the two images, checksum and private note identifying this physical Wavy together. If reads fail or differ, keep the files for your own investigation and start again in a new timestamped folder; never write until verification succeeds.

## 5. Verify the supplied firmware package

The six original binary components must match the release manifest. These independent expected digests are for **Christmas-2026-RC1 only**. Never edit the binary files. The package also contains `firmware.json`, `firmware.sig`, `unit.json` and `unit.sig`; preserve these unchanged. Hashes detect corruption or mix-ups; they do not prove the identity of an unknown sender.

```powershell
$expected = @{
  'firmware.ino.bootloader.bin' = '84bb365666003b051f564d04380d0cf5d9d85c420ddafe9fc863071b49e49bfc'
  'firmware.ino.partitions.bin' = '37a892ce917cc09c676a2fe235f5cbe09ef7ced3eea2d8e8bfa922a49f54ee13'
  'boot_app0.bin' = 'f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0'
  'firmware.ino.bin' = '184d7f55f1dad413f4febe179162359d1d58ea86c13f03d6c0ad53baa60411e7'
  'firmware.ino.app1.bin' = '184d7f55f1dad413f4febe179162359d1d58ea86c13f03d6c0ad53baa60411e7'
  'assets.bin' = '57e9069293dae441290ff25b9e95725df9502fb29d2bab60cc1dc9aee5c0f86b'
}
foreach ($name in $expected.Keys) {
  $actual = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $fw $name) -ErrorAction Stop).Hash
  if ($actual -ne $expected[$name]) { throw "Firmware checksum mismatch: $name" }
  Write-Host "OK $name"
}
```

All six must say OK. A mismatch means stop and obtain a fresh trusted copy of the exact distribution. Never bypass these checks.

## 6. Check partial update compatibility

The supplied release explicitly supports the original shipped development firmware `v2.0.3-30-g4d42d7e`, that application with the RC1 assets, and the RC1 itself. Both application slots are supported if the selected slot is known. A version label alone is insufficient. Verify the backup's partition table, bootloader region, active OTA slot, application and assets. This command **only reads local files**. It does not connect to or modify Wavy. No personal bytes are printed.

Paste this entire block once. It uses the two previously verified files and the known release manifest; it rejects unknown security/storage patterns or ambiguous boot selection. The result is `app0 MATCH`, `app0 DIFFERENT`, `app1 MATCH` or `app1 DIFFERENT`.

```powershell
$env:WAVY_BACKUP = "$backup\flash-full.bin"
$env:WAVY_FIRMWARE = $fw
$check = @'
import hashlib, json, os, pathlib, struct, zlib, sys
b = pathlib.Path(os.environ['WAVY_BACKUP']).read_bytes()
f = pathlib.Path(os.environ['WAVY_FIRMWARE'])
m = json.loads((f/'firmware.json').read_text(encoding='utf-8'))
def sha(x): return hashlib.sha256(x).hexdigest()
def need(condition, reason):
    if not condition: raise SystemExit('STOP: '+reason)
need(len(b)==0x1000000, 'incorrect backup length')
need(m['sourceCommit']=='7134d858b3adf13ff285afb1412578ae2b5eb2f9', 'wrong manifest')
need(b[0x8000:0x9000]==(f/'firmware.ino.partitions.bin').read_bytes().ljust(4096,b'\xff'), 'unknown table')
need(sha(b[:0x8000])=='6969c8b9476d2d7db5c995f15426f7d83fcca2ef892a33c3e88c61d0f185a3ee', 'unknown bootloader region')
need(b[0xff0000:]==b'\xff'*65536 and b'phos-enroll' not in b[0x9000:0xe000], 'possible enrollment')
valid=[]
for off in (0xe000,0xf000):
    e=b[off:off+32]
    if e==b'\xff'*32 or e==b'\0'*4+b'\xff'*28: continue
    seq,state,crc=struct.unpack('<I20xII',e)
    need(0<seq<0xffffffff and state in (2,0xffffffff) and crc==zlib.crc32(e[:4],0xffffffff), 'unsafe OTA selection')
    valid.append(seq)
need(valid and len(set(valid))==len(valid), 'ambiguous OTA selection')
slot=(max(valid)-1)%2
known=[(2207120,'ed8698517bff8f97b8e319bc10873346de227672c5eb1cc028f8347585333cd6'),(2268464,'184d7f55f1dad413f4febe179162359d1d58ea86c13f03d6c0ad53baa60411e7')]
offsets=(0x10000,0x490000)
def app_id(i):
    o=offsets[i]
    return next((h for n,h in known if sha(b[o:o+n])==h),None)
active=app_id(slot)
need(active is not None, 'unrecognized active application')
other=offsets[1-slot]
need(b[other:other+0x480000]==b'\xff'*0x480000 or app_id(1-slot), 'unrecognized fallback slot')
old=sha(b[0x910000:0x910000+932532])=='2f2bf1b6ff4eb71e53026e84f0ee0343dfebcf046717fdb21072772eb80e52c4'
new=(f/'assets.bin').read_bytes()
match=b[0x910000:0x910000+len(new)]==new
need(old or match, 'unknown asset pack')
need(active==known[0][1] or match, 'unrecognized app/asset combination')
print('app'+str(slot), 'MATCH' if match else 'DIFFERENT')
'@ | python -
if ($LASTEXITCODE -ne 0 -or $check -notmatch '^app[01] (MATCH|DIFFERENT)$') { throw 'Compatibility check failed: STOP' }
$check
$slot = ($check -split ' ')[0]
$assetState = ($check -split ' ')[1]
if ($slot -eq 'app0') { $appAddress = '0x10000'; $appFile = Join-Path $fw 'firmware.ino.bin' }
elseif ($slot -eq 'app1') { $appAddress = '0x490000'; $appFile = Join-Path $fw 'firmware.ino.app1.bin' }
else { throw 'Unknown application slot' }
```

If this reports STOP, do not flash either slot or guess a fix. Ask Alex. The backup may be perfectly valid but from an unsupported version. A compatible result is not a substitute for the physical/security checks in section 3.

## 7. Preferred partial update — writes flash

**Only after sections 1–6 pass:** this replaces the selected application image and, if necessary, the assets. The other OTA slot, bootloader, partition table, OTA selection, ordinary NVS and writable internal filesystem are not intentionally written. Settings and appointments are therefore retained by the layout, subject to normal firmware migration/initialization and storage health. The SD card is not written by esptool. A working backup is still mandatory. Do not disconnect until all verification is complete.

Review `$check`, `$appAddress` and `$appFile`; for Robin's original app0, the address is `0x10000`. For app1 it is `0x490000`. Run the following only if you intend to install this release.

```powershell
$check; $appAddress; $appFile; $assetState
```

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 --after no-reset write-flash --flash-mode dio --flash-freq 80m --flash-size 16MB $appAddress $appFile
if ($LASTEXITCODE -ne 0) { throw 'Application write failed: STOP' }
```

The successful write should report validation of the written data. If and only if `DIFFERENT`, update the asset pack at `0x910000`. If `MATCH`, the following block will skip the asset write.

```powershell
if ($assetState -eq 'DIFFERENT') {
  python -m esptool --chip esp32s3 --port $port --baud 460800 --after no-reset write-flash 0x910000 "$fw\assets.bin"
  if ($LASTEXITCODE -ne 0) { throw 'Asset write failed: STOP' }
} elseif ($assetState -ne 'MATCH') { throw 'Unknown asset status: STOP' }
```

Verify both components against the actual local files before starting Wavy. `verify-flash` is a read-only comparison.

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 --after no-reset verify-flash $appAddress $appFile 0x910000 "$fw\assets.bin"
if ($LASTEXITCODE -ne 0) { throw 'Post-write verification failed: STOP' }
```

Go to section 10 to restart. Do **not** continue to full installation or restoration merely because those procedures follow on the page.

## 8. Full firmware installation — separate recovery route

**Warning: this is not the normal update.** It writes the bootloader, partition table, boot selector, app0 and assets. It selects app0 for boot, replacing the previous OTA selection; app1 is not written in this manifest's full plan. The supplied package has a compatible-layout `preserve-v1` full plan, so these instructions require a successful sections 1–6 preflight, a healthy ordinary-storage device and a verified backup. The NVS and writable filesystem are not explicitly erased, but settings/appointments could still be lost after a boot or due to existing damage. It is not a factory reset. No reset-storage installation is provided here: the supplied clean-install manifest does not replace the required unit-specific storage and security validation in this guide. If the device is unrecognized, its layout differs, or the preflight cannot run, ask Alex to assess it instead of forcing this command.

| Component | Flash address | File |
|---|---|---|
| Bootloader | `0x0` | firmware.ino.bootloader.bin |
| Partition table | `0x8000` | firmware.ino.partitions.bin |
| OTA selector | `0xE000` | boot_app0.bin |
| Application (app0) | `0x10000` | firmware.ino.bin |
| Assets | `0x910000` | assets.bin |

Do not run this unless Alex has advised the full installation in place of section 7. Check the hardware, security state, backup, compatibility and all component hashes again if a new session or connection was started.

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 --after no-reset write-flash --flash-mode dio --flash-freq 80m --flash-size 16MB 0x0 "$fw\firmware.ino.bootloader.bin" 0x8000 "$fw\firmware.ino.partitions.bin" 0xe000 "$fw\boot_app0.bin" 0x10000 "$fw\firmware.ino.bin" 0x910000 "$fw\assets.bin"
if ($LASTEXITCODE -ne 0) { throw 'Full installation failed: STOP' }
```

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 --after no-reset verify-flash --flash-mode dio --flash-freq 80m --flash-size 16MB 0x0 "$fw\firmware.ino.bootloader.bin" 0x8000 "$fw\firmware.ino.partitions.bin" 0xe000 "$fw\boot_app0.bin" 0x10000 "$fw\firmware.ino.bin" 0x910000 "$fw\assets.bin"
if ($LASTEXITCODE -ne 0) { throw 'Full installation verification failed: STOP' }
```

Only after success, use section 10. The full installation writes defined files only; **never issue a whole-chip erase** as a shortcut.

## 9. Restore a verified device backup — last-resort recovery

**DANGER: overwrites all 16 MiB**, including existing Wi-Fi profiles, appointments, settings, applications, assets and previously saved state. Do not use as a routine diagnostic. A full backup is device-specific, not a firmware installer. The backup must belong to this exact physical Wavy and must predate the problem. A backup cannot restore eFuses or undo security enrollment. If the device's security state has ever changed or its history is uncertain, stop and seek assistance. Restoring legacy firmware can also leave the retained RTC time needing correction; after rollback check date, time and time zone before alarms or appointments.

First make and verify a NEW full backup of the current flash (sections 1–4), even if it is malfunctioning. Keep it separately. Confirm current security state, chip identity/MAC and original backup provenance privately. Restore only with explicit operator approval and a compatible, ordinary-storage, unenrolled Wavy. Select the earlier known-good backup folder using its full path; do not select the new backup by mistake.

```powershell
$restoreDir = Read-Host 'Full path to the EARLIER verified backup folder'
$restoreFile = Join-Path $restoreDir 'flash-full.bin'
$restoreCheck = Join-Path $restoreDir 'flash-verify.bin'
$recorded = (Get-Content -LiteralPath (Join-Path $restoreDir 'backup.sha256') -Raw -ErrorAction Stop).Trim()
if ($recorded -notmatch '^[0-9a-fA-F]{64}$') { throw 'Invalid original checksum' }
foreach ($path in @($restoreFile,$restoreCheck)) {
  if ((Get-Item -LiteralPath $path -ErrorAction Stop).Length -ne 16777216 -or (Get-FileHash -Algorithm SHA256 -LiteralPath $path -ErrorAction Stop).Hash -ne $recorded) { throw 'Original backup failed verification: STOP' }
}
Write-Host 'Both original images match recorded SHA-256'
```

After confirming the same physical unit and unchanged security configuration, and only with the operator's approval, restore the exact original bytes. `keep` preserves the backup's boot header settings; do not substitute other flash options or force a write.

```powershell
python -m esptool --chip esp32s3 --port $port --baud 460800 --after no-reset write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 $restoreFile
if ($LASTEXITCODE -ne 0) { throw 'Restore write failed: STOP' }
```

Independently read the whole flash before restarting and compare with the original hash. Save this into the NEW backup folder, not the old one.

```powershell
python -m esptool --chip esp32s3 --port $port --baud 921600 --after no-reset read-flash 0x0 0x1000000 "$backup\restored-verify.bin"
if ($LASTEXITCODE -ne 0) { throw 'Restore readback failed: STOP' }
if ((Get-Item -LiteralPath "$backup\restored-verify.bin" -ErrorAction Stop).Length -ne 16777216 -or (Get-FileHash -Algorithm SHA256 -LiteralPath "$backup\restored-verify.bin" -ErrorAction Stop).Hash -ne $recorded) { throw 'Restore verification mismatch: STOP' }
Write-Host 'Restored flash matches original verified backup'
```

Restart per section 10. Expect the **earlier backup's** version, not necessarily the Christmas Magic revision. Check the clock before relying on scheduled notifications. Never give these images to another Wavy owner.

## 10. Restart and confirm

The established restart command is:

```powershell
python -m esptool --chip esp32s3 --port $port run
if ($LASTEXITCODE -ne 0) { throw 'Restart command failed; seek assistance' }
```

Wait for normal startup. Open Settings (upward swipe starting right at the lower edge of a normal page) → System → About. After a Christmas update expect `v2.0.3-126-g7134d85`; release/build labels may be UNSET. Check time/time zone, Agenda, Wi-Fi, sound, MD-349 library and Settings. On this firmware the browser settings address is in About/Network. Do not expose private information while reporting a problem. Keep the verified backup permanently, even after a successful update.

## 11. If anything goes wrong

| Symptom | Safe response |
|---|---|
| Python or esptool not found | Reopen PowerShell after installation; run the version checks. Use only 5.7.0 for this procedure. |
| COM port absent | Check the data cable, USB port, Windows Device Manager and enumeration. Disconnect/reconnect normally and repeat the three port listings. |
| Access denied / port busy | Close other serial tools and applications; recheck COM port. Do not elevate privileges as a substitute for correct port ownership. |
| Connection failed before any write | Check adequate power, data cable and port. Retry normal connection once. If still blocked, seek help; no manual BOOT/RESET procedure is required here. |
| Capacity, revision, security or compatibility does not match | Stop. Do not override warnings, repartition, erase or modify eFuses. |
| Backup size/hash differs | Stop. Repeat a fresh paired read in a new folder. Do not use a partial or unverified dump. |
| Firmware file checksum differs | Stop. Replace with the exact trusted RC1 distribution and check all components again. |
| A write is interrupted or verification fails | Stop further writes; leave the cable connected if safe. Keep the verified backup, note the failing stage and seek Alex's help. Do not boot a partially updated image intentionally or try random offsets, force flags or whole-chip erase. |
| Restart fails or display stays dark | Recheck COM port, power and cable. Do not repeatedly flash; seek help with the verified backup available. |
| Version differs from expected | Check System → About again. Confirm the selected slot and package; do not write another slot by guessing. |

## 12. Technical reference

Release commit: `7134d858b3adf13ff285afb1412578ae2b5eb2f9`. The supplied, signed-manifest package is a development-storage personal release. This guide verifies the component bytes and compatibility; it does not provision hardware, authenticate a new signing key, or install software over the air.

| Flash region | Offset | Size | Normal partial update |
|---|---:|---:|---|
| Bootloader area | 0x0 | 32 KiB | Preserved |
| Partition table | 0x8000 | 4 KiB | Preserved |
| NVS | 0x9000 | 20 KiB | Preserved |
| OTA data | 0xE000 | 8 KiB | Preserved |
| app0 | 0x10000 | 4.5 MiB | Only if selected |
| app1 | 0x490000 | 4.5 MiB | Only if selected |
| Assets | 0x910000 | 6 MiB | Conditional |
| Writable filesystem | 0xF10000 | 896 KiB | Preserved |
| Reserved secure NVS | 0xFF0000 | 64 KiB | Preserved / unused in this release |

The open-source Phosphor firmware is based on Melih Koray's project and the Christmas branch of Alex's fork. See the accompanying manual for attribution and source information. Further technical reference: Espressif's esptool documentation (docs.espressif.com/projects/esptool/) and Waveshare's ESP32-S3-Touch-LCD-3.49 documentation (docs.waveshare.com/ESP32-S3-Touch-LCD-3.49). No network connection is needed to read this guide.
