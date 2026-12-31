#pragma once
// Complete transparent winmm.dll proxy for Wizardry 8 (Vanilla 1.2.4 + wiz8-widescreen).
// Forwards all named exports of system SysWOW64\winmm.dll via zero-overhead naked JMP thunks.

#include <windows.h>

#define WINMM_PROXY_LIST(X) \
    X(0, CloseDriver) \
    X(1, DefDriverProc) \
    X(2, DriverCallback) \
    X(3, DrvGetModuleHandle) \
    X(4, GetDriverModuleHandle) \
    X(5, NotifyCallbackData) \
    X(6, OpenDriver) \
    X(7, PlaySound) \
    X(8, PlaySoundA) \
    X(9, PlaySoundW) \
    X(10, SendDriverMessage) \
    X(11, WOW32DriverCallback) \
    X(12, WOW32ResolveMultiMediaHandle) \
    X(13, WOWAppExit) \
    X(14, aux32Message) \
    X(15, auxGetDevCapsA) \
    X(16, auxGetDevCapsW) \
    X(17, auxGetNumDevs) \
    X(18, auxGetVolume) \
    X(19, auxOutMessage) \
    X(20, auxSetVolume) \
    X(21, joy32Message) \
    X(22, joyConfigChanged) \
    X(23, joyGetDevCapsA) \
    X(24, joyGetDevCapsW) \
    X(25, joyGetNumDevs) \
    X(26, joyGetPos) \
    X(27, joyGetPosEx) \
    X(28, joyGetThreshold) \
    X(29, joyReleaseCapture) \
    X(30, joySetCapture) \
    X(31, joySetThreshold) \
    X(32, mci32Message) \
    X(33, mciDriverNotify) \
    X(34, mciDriverYield) \
    X(35, mciExecute) \
    X(36, mciFreeCommandResource) \
    X(37, mciGetCreatorTask) \
    X(38, mciGetDeviceIDA) \
    X(39, mciGetDeviceIDFromElementIDA) \
    X(40, mciGetDeviceIDFromElementIDW) \
    X(41, mciGetDeviceIDW) \
    X(42, mciGetDriverData) \
    X(43, mciGetErrorStringA) \
    X(44, mciGetErrorStringW) \
    X(45, mciGetYieldProc) \
    X(46, mciLoadCommandResource) \
    X(47, mciSendCommandA) \
    X(48, mciSendCommandW) \
    X(49, mciSendStringA) \
    X(50, mciSendStringW) \
    X(51, mciSetDriverData) \
    X(52, mciSetYieldProc) \
    X(53, mid32Message) \
    X(54, midiConnect) \
    X(55, midiDisconnect) \
    X(56, midiInAddBuffer) \
    X(57, midiInClose) \
    X(58, midiInGetDevCapsA) \
    X(59, midiInGetDevCapsW) \
    X(60, midiInGetErrorTextA) \
    X(61, midiInGetErrorTextW) \
    X(62, midiInGetID) \
    X(63, midiInGetNumDevs) \
    X(64, midiInMessage) \
    X(65, midiInOpen) \
    X(66, midiInPrepareHeader) \
    X(67, midiInReset) \
    X(68, midiInStart) \
    X(69, midiInStop) \
    X(70, midiInUnprepareHeader) \
    X(71, midiOutCacheDrumPatches) \
    X(72, midiOutCachePatches) \
    X(73, midiOutClose) \
    X(74, midiOutGetDevCapsA) \
    X(75, midiOutGetDevCapsW) \
    X(76, midiOutGetErrorTextA) \
    X(77, midiOutGetErrorTextW) \
    X(78, midiOutGetID) \
    X(79, midiOutGetNumDevs) \
    X(80, midiOutGetVolume) \
    X(81, midiOutLongMsg) \
    X(82, midiOutMessage) \
    X(83, midiOutOpen) \
    X(84, midiOutPrepareHeader) \
    X(85, midiOutReset) \
    X(86, midiOutSetVolume) \
    X(87, midiOutShortMsg) \
    X(88, midiOutUnprepareHeader) \
    X(89, midiStreamClose) \
    X(90, midiStreamOpen) \
    X(91, midiStreamOut) \
    X(92, midiStreamPause) \
    X(93, midiStreamPosition) \
    X(94, midiStreamProperty) \
    X(95, midiStreamRestart) \
    X(96, midiStreamStop) \
    X(97, mixerClose) \
    X(98, mixerGetControlDetailsA) \
    X(99, mixerGetControlDetailsW) \
    X(100, mixerGetDevCapsA) \
    X(101, mixerGetDevCapsW) \
    X(102, mixerGetID) \
    X(103, mixerGetLineControlsA) \
    X(104, mixerGetLineControlsW) \
    X(105, mixerGetLineInfoA) \
    X(106, mixerGetLineInfoW) \
    X(107, mixerGetNumDevs) \
    X(108, mixerMessage) \
    X(109, mixerOpen) \
    X(110, mixerSetControlDetails) \
    X(111, mmDrvInstall) \
    X(112, mmGetCurrentTask) \
    X(113, mmTaskBlock) \
    X(114, mmTaskCreate) \
    X(115, mmTaskSignal) \
    X(116, mmTaskYield) \
    X(117, mmioAdvance) \
    X(118, mmioAscend) \
    X(119, mmioClose) \
    X(120, mmioCreateChunk) \
    X(121, mmioDescend) \
    X(122, mmioFlush) \
    X(123, mmioGetInfo) \
    X(124, mmioInstallIOProcA) \
    X(125, mmioInstallIOProcW) \
    X(126, mmioOpenA) \
    X(127, mmioOpenW) \
    X(128, mmioRead) \
    X(129, mmioRenameA) \
    X(130, mmioRenameW) \
    X(131, mmioSeek) \
    X(132, mmioSendMessage) \
    X(133, mmioSetBuffer) \
    X(134, mmioSetInfo) \
    X(135, mmioStringToFOURCCA) \
    X(136, mmioStringToFOURCCW) \
    X(137, mmioWrite) \
    X(138, mmsystemGetVersion) \
    X(139, mod32Message) \
    X(140, mxd32Message) \
    X(141, sndPlaySoundA) \
    X(142, sndPlaySoundW) \
    X(143, tid32Message) \
    X(144, timeBeginPeriod) \
    X(145, timeEndPeriod) \
    X(146, timeGetDevCaps) \
    X(147, timeGetSystemTime) \
    X(148, timeGetTime) \
    X(149, timeKillEvent) \
    X(150, timeSetEvent) \
    X(151, waveInAddBuffer) \
    X(152, waveInClose) \
    X(153, waveInGetDevCapsA) \
    X(154, waveInGetDevCapsW) \
    X(155, waveInGetErrorTextA) \
    X(156, waveInGetErrorTextW) \
    X(157, waveInGetID) \
    X(158, waveInGetNumDevs) \
    X(159, waveInGetPosition) \
    X(160, waveInMessage) \
    X(161, waveInOpen) \
    X(162, waveInPrepareHeader) \
    X(163, waveInReset) \
    X(164, waveInStart) \
    X(165, waveInStop) \
    X(166, waveInUnprepareHeader) \
    X(167, waveOutBreakLoop) \
    X(168, waveOutClose) \
    X(169, waveOutGetDevCapsA) \
    X(170, waveOutGetDevCapsW) \
    X(171, waveOutGetErrorTextA) \
    X(172, waveOutGetErrorTextW) \
    X(173, waveOutGetID) \
    X(174, waveOutGetNumDevs) \
    X(175, waveOutGetPitch) \
    X(176, waveOutGetPlaybackRate) \
    X(177, waveOutGetPosition) \
    X(178, waveOutGetVolume) \
    X(179, waveOutMessage) \
    X(180, waveOutOpen) \
    X(181, waveOutPause) \
    X(182, waveOutPrepareHeader) \
    X(183, waveOutReset) \
    X(184, waveOutRestart) \
    X(185, waveOutSetPitch) \
    X(186, waveOutSetPlaybackRate) \
    X(187, waveOutSetVolume) \
    X(188, waveOutUnprepareHeader) \
    X(189, waveOutWrite) \
    X(190, wid32Message) \
    X(191, wod32Message)

static constexpr int kWinmmProxyCount = 192;

extern "C" {
    FARPROC g_winmmReal[kWinmmProxyCount] = {};
}

static HMODULE g_realWinmmModule = nullptr;

static bool InitWinmmProxy() {
    if (g_realWinmmModule) return true;
    wchar_t sysDir[MAX_PATH] = {};
    UINT n = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (n == 0 || n + 12 >= MAX_PATH) return false;
    wcscat_s(sysDir, L"\\winmm.dll");
    g_realWinmmModule = LoadLibraryW(sysDir);
    if (!g_realWinmmModule) return false;

    static const char* const kNames[kWinmmProxyCount] = {
#define WINMM_NAME_ENTRY(idx, name) #name,
        WINMM_PROXY_LIST(WINMM_NAME_ENTRY)
#undef WINMM_NAME_ENTRY
    };
    for (int i = 0; i < kWinmmProxyCount; ++i) {
        g_winmmReal[i] = GetProcAddress(g_realWinmmModule, kNames[i]);
    }
    return true;
}

#define WINMM_DEFINE_THUNK(idx, name) \
    extern "C" __declspec(naked) void WinmmFwd_##name() { \
        __asm { jmp dword ptr [g_winmmReal + (idx) * 4] } \
    }

WINMM_PROXY_LIST(WINMM_DEFINE_THUNK)
#undef WINMM_DEFINE_THUNK
