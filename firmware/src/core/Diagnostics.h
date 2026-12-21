#pragma once
#include <stdint.h>

// Numeric-only events: never pass credentials, SSIDs, URLs or arbitrary text.
// Task context only, not ISR. Level: 0 off, 1 error, 2 warn, 3 info, 4 debug.
#ifndef PHOSPHOR_DIAG_LEVEL
#define PHOSPHOR_DIAG_LEVEL 4
#endif
#define DIAG_EVENTS(X) \
 X(Boot,3,"SYS","boot reset_reason=%ld v2=%ld") \
 X(AudioInit,3,"AUD","audio init ready=%ld") \
 X(TaskFailed,1,"SYS","task allocation failed id=%ld") \
 X(ProvisionStart,3,"NET","provisioning started") \
 X(ProvisionEnd,3,"NET","provisioning ended elapsed_ms=%ld connected=%ld") \
 X(PortalStart,3,"NET","portal started") \
 X(PortalEnd,3,"NET","portal stopped elapsed_ms=%ld reason=%ld") \
 X(LinkUp,3,"NET","station associated") \
 X(GotIp,3,"NET","IP acquired") \
 X(LostIp,2,"NET","IP lost") \
 X(LinkDown,2,"NET","link down reason=%ld") \
 X(JoinFail,2,"NET","candidate join failed elapsed_ms=%ld") \
 X(Profiles,3,"NET","profiles=%ld active=%ld") \
 X(Nvs,3,"NET","NVS used_entries=%ld available=%ld") \
 X(Retry,3,"NET","saved network retry=%ld interval_ms=%ld") \
 X(Rssi,4,"NET","rssi_dbm=%ld") \
 X(Services,3,"NET","network services started") \
 X(TimeSync,3,"NET","RTC synchronized") \
 X(Timezone,3,"NET","timezone updated") \
 X(JoinStart,3,"NET","candidate join started") \
 X(JoinEnd,3,"NET","candidate join result=%ld elapsed_ms=%ld") \
 X(ScanStart,3,"NET","scan started") \
 X(ScanEnd,3,"NET","scan result=%ld elapsed_ms=%ld") \
 X(Stack,4,"MEM","task=%ld stack_min_free_bytes=%ld") \
 X(Card,3,"SD","state=%ld tracks=%ld") \
 X(RadioState,4,"AUD","radio state=%ld") \
 X(RadioConnectFail,4,"AUD","radio connect failed") \
 X(RadioStall,4,"AUD","radio no PCM running=%ld buffered=%ld") \
 X(RadioGap,4,"AUD","radio PCM poll gap_ms=%ld buffered=%ld") \
 X(AudioCodecStart,3,"AUD","opening audio codec") \
 X(AudioCodecReady,3,"AUD","audio codec ready") \
 X(RadioReady,3,"AUD","radio ready") \
 X(RadioCodecFail,1,"AUD","radio codec unavailable") \
 X(RadioI2sFail,1,"AUD","radio I2S setup failed") \
 X(ToneRequest,4,"AUD","tone request src=%ld count=%ld") \
 X(ToneAccept,4,"AUD","tone accept src=%ld gen=%ld") \
 X(ToneReject,4,"AUD","tone reject src=%ld off=%ld") \
 X(ToneMix,4,"AUD","tone mix src=%ld gen=%ld") \
 X(ToneWrite,4,"AUD","tone write src=%ld bytes=%ld") \
 X(ToneCancel,4,"AUD","tone cancel src=%ld gen=%ld") \
 X(BatteryRaw,4,"BAT","raw=%ld mv=%ld") \
 X(BatteryFilter,4,"BAT","filtered_mv=%ld pct=%ld") \
 X(BatteryState,4,"BAT","inferred_charge=%ld samples=%ld") \
 X(RtcRead,4,"RTC","valid=%ld stored_offset=%ld") \
 X(RtcFail,4,"RTC","writeback failed") \
 X(ZoneFail,4,"RTC","zone save failed") \
 X(Memory,4,"MEM","") \
 X(HeapDetail,4,"MEM","") \
 X(BrowserFailed,2,"SD","library open failed allocation_bytes=%ld") \
 X(BrowserBusy,3,"SD","library unavailable during scan") \
 X(BrowserUnavailable,2,"SD","library storage or catalog unavailable") \
 X(SnowAllocation,3,"MEM","snow particles=%ld failure_mask=%ld")
#define DIAG_ENUM(n,l,s,f) n,
enum class DiagEvent : uint8_t { DIAG_EVENTS(DIAG_ENUM) Count };
#undef DIAG_ENUM
// IDs are stable for serial decoding; no task handles cross task lifetimes.
enum class DiagTask : int32_t { Loop=1, WifiSetup, AudioInit, AudioOut, Radio, Logger };
enum class DiagPhase : int32_t { Hardware=1, NetworkStarted, AudioReady, ProvisionStart, PortalStart, ProvisionEnd, NetworkCleanup, ScanStart, ScanEnd, JoinStart, JoinEnd, RadioChange, Periodic, LibraryOpen };
void Diag_Begin();
void Diag_Event(DiagEvent event, int32_t a=0, int32_t b=0);
void Diag_Memory(DiagPhase phase);
void Diag_Stack(DiagTask task);
