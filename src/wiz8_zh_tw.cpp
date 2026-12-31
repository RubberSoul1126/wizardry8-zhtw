// Wizardry 8 (Fan-Patch 1.28 build 6735) Traditional Chinese Font Hook DLL
// Loaded via cfagent1.28.dll proxy (forwards to cfagent1.28_orig.dll).
// Renders Unicode characters >= 0x0100 (excluding spell icons 0xFFF0-0xFFF4)
// via cached GDI bitmap glyphs matched to each SGP font's exact height and
// dynamic 16BPP palette color, while preserving native .sti glyphs for ASCII.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>
#include <intrin.h>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <unordered_map>
#include <string>
#include <vector>

#ifdef WIZ8_TARGET_VANILLA124
#include "winmm_proxy.h"
#endif

// ---------------------------------------------------------------------------
// SGP / Wizardry 8 (Fan-Patch 1.28 build 6735) exact memory layout
// ---------------------------------------------------------------------------
#pragma pack(push, 1)
struct SGPRect {
    int32_t iLeft;
    int32_t iTop;
    int32_t iRight;
    int32_t iBottom;
};

struct SGPPaletteEntry {
    uint8_t peRed;
    uint8_t peGreen;
    uint8_t peBlue;
    uint8_t peFlags;
};

struct ETRLEObject {
    uint32_t uiDataOffset;
    uint32_t uiDataLength;
    int16_t  sOffsetX;
    int16_t  sOffsetY;
    uint16_t usHeight;
    uint16_t usWidth;
};

struct SGPVObject {
    uint32_t         fFlags;          // +0x00
    uint32_t         uiSizePixData;   // +0x04
    SGPPaletteEntry* pPaletteEntry;   // +0x08
    uint32_t         TransparentColor;// +0x0C
    uint16_t*        p16BPPPalette;   // +0x10
    uint8_t*         pPixData;        // +0x14
    ETRLEObject*     pETRLEObject;    // +0x18
    void*            p16BPPObject;    // +0x1C
    uint16_t*        pShades[48];     // +0x20..+0xDF
    uint16_t*        pShadeCurrent;   // +0xE0
};

struct FontTranslationTable {
    uint16_t  usNumberOfSymbols;
    uint16_t  _pad;
    uint16_t* DynamicArrayOf16BitValues;
};

struct FontManager {
    uint16_t              usDefaultPixelDepth;
    uint16_t              _pad;
    FontTranslationTable* pTranslationTable;
};
#pragma pack(pop)

static_assert(offsetof(SGPVObject, pPixData) == 0x14, "pPixData offset");
static_assert(offsetof(SGPVObject, pETRLEObject) == 0x18, "pETRLEObject offset");
static_assert(offsetof(SGPVObject, pShadeCurrent) == 0xE0, "pShadeCurrent offset");
static_assert(offsetof(FontTranslationTable, DynamicArrayOf16BitValues) == 0x04, "DynamicArray offset");
static_assert(offsetof(FontManager, pTranslationTable) == 0x04, "pTranslationTable offset");

#ifdef WIZ8_TARGET_VANILLA124
// Globals in official vanilla Wiz8.exe (GOG/Steam 1.2.4)
static auto& gbPixelDepth     = *reinterpret_cast<uint8_t*>(0x005FF450);
static auto& FontDefault      = *reinterpret_cast<int32_t*>(0x005FF5F0);
static auto& FontDestBuffer   = *reinterpret_cast<uint32_t*>(0x005FF5F4);
static auto& FontDestRegion   = *reinterpret_cast<SGPRect*>(0x005FF600);
static auto& FontShadow16     = *reinterpret_cast<uint16_t*>(0x005FF610);
static auto& FontDestWrap     = *reinterpret_cast<uint8_t*>(0x00650E38);
static auto& FontForeground16 = *reinterpret_cast<uint16_t*>(0x00650E3A);
static auto& FontBackground16 = *reinterpret_cast<uint16_t*>(0x00650E3C);
static auto& FontForeground8  = *reinterpret_cast<uint8_t*>(0x00650E3E);
static auto& FontBackground8  = *reinterpret_cast<uint8_t*>(0x00650E3F);
static auto* FontObjs         =  reinterpret_cast<SGPVObject**>(0x006EB6A0);
static auto& pFManager        = *reinterpret_cast<FontManager**>(0x006EB704);
#else
// Globals in Wiz8_v128.exe (Fan-Patch 1.28 build 6735/6850)
static auto& gbPixelDepth     = *reinterpret_cast<uint8_t*>(0x005FF450);
static auto& FontDefault      = *reinterpret_cast<int32_t*>(0x005FF5F0);
static auto& FontDestBuffer   = *reinterpret_cast<uint32_t*>(0x005FF5F4);
static auto& FontDestRegion   = *reinterpret_cast<SGPRect*>(0x005FF600);
static auto& FontShadow16     = *reinterpret_cast<uint16_t*>(0x005FF610);
static auto& FontDestWrap     = *reinterpret_cast<uint8_t*>(0x0065123C);
static auto& FontForeground16 = *reinterpret_cast<uint16_t*>(0x0065123E);
static auto& FontBackground16 = *reinterpret_cast<uint16_t*>(0x00651240);
static auto& FontForeground8  = *reinterpret_cast<uint8_t*>(0x00651242);
static auto& FontBackground8  = *reinterpret_cast<uint8_t*>(0x00651243);
static auto* FontObjs         =  reinterpret_cast<SGPVObject**>(0x006EBAC0);
static auto& pFManager        = *reinterpret_cast<FontManager**>(0x006EBB24);
#endif

// Engine helper functions in Wiz8_v128.exe (build 6735)
using vswprintf_t    = int (__cdecl*)(wchar_t*, const wchar_t*, va_list);
using LockSurf_t     = uint8_t* (__cdecl*)(uint32_t, uint32_t*);
using UnlockSurf_t   = void (__cdecl*)(uint32_t);
using BltClipped_t   = uint8_t (__cdecl*)(SGPVObject*, int32_t, int32_t, int32_t, SGPRect*);
using Blt8Mono_t     = uint8_t (__cdecl*)(uint8_t*, uint32_t, SGPVObject*, int32_t, int32_t, uint16_t, SGPRect*, uint8_t, uint8_t);
using Blt8Trans_t    = uint8_t (__cdecl*)(uint16_t*, uint32_t, SGPVObject*, int32_t, int32_t, uint16_t, SGPRect*);
using Blt16Mono_t    = uint8_t (__cdecl*)(uint16_t*, uint32_t, SGPVObject*, int32_t, int32_t, uint16_t, SGPRect*, uint16_t, uint16_t, uint16_t);
using Blt16Trans_t   = uint8_t (__cdecl*)(uint16_t*, uint32_t, SGPVObject*, int32_t, int32_t, uint16_t, SGPRect*);
using Invalidate_t   = void (__cdecl*)(int32_t, int32_t, int32_t, int32_t, uint32_t);
using OpNew_t        = void* (__cdecl*)(size_t);
using OpDelete_t     = void (__cdecl*)(void*);
using Get16BPP_t     = uint16_t (__cdecl*)(uint32_t);
using FileRead_t     = uint8_t (__cdecl*)(int32_t, void*, uint32_t, uint32_t*);
using Malloc_t       = void* (__cdecl*)(size_t);
using Swprintf_t     = int (__cdecl*)(wchar_t*, const wchar_t*, ...);
using GetFontHeight_t = uint16_t (__cdecl*)(int32_t);
using SetFontShadow_t = void (__cdecl*)(uint8_t);
using DrawWrappedTextLine_t = uint8_t (__cdecl*)(
    wchar_t*, int32_t, int32_t, int32_t, int32_t, uint8_t, uint8_t, uint8_t, uint32_t);
using DialogTextEntryCtor_t = void* (__thiscall*)(
    void*, const wchar_t*, const wchar_t*, uint32_t, uint32_t,
    const SGPRect*, int32_t, uint8_t, uint32_t, uint8_t);
using TextBufferDtor_t = void (__thiscall*)(void*);
using AreaSelectEntry_t = uint8_t (__thiscall*)(void*, int32_t);
using AreaClearSelection_t = uint8_t (__thiscall*)(void*);
using AreaConfigure_t = void (__thiscall*)(void*, const SGPRect*, int32_t, uint32_t);

#ifdef WIZ8_TARGET_VANILLA124
static inline vswprintf_t  GameVswprintf() { return *reinterpret_cast<vswprintf_t*>(0x005EB1F0); }
static inline Malloc_t     GameMalloc()    { return *reinterpret_cast<Malloc_t*>(0x005EB1A0); }
static auto& GameFont12Point1         = *reinterpret_cast<int32_t*>(0x00683648);
static auto GameFileRead              = reinterpret_cast<FileRead_t>(0x00404EA0);
static auto GameLockSurface           = reinterpret_cast<LockSurf_t>(0x00402B90);
static auto GameUnlockSurface         = reinterpret_cast<UnlockSurf_t>(0x00402C30);
static auto GameSetFontShadow         = reinterpret_cast<SetFontShadow_t>(0x00406C90);
static auto GameGetFontHeight         = reinterpret_cast<GetFontHeight_t>(0x004071F0);
static auto GameGet16BPPColor         = reinterpret_cast<Get16BPP_t>(0x004104B0);
static auto GameBltIsClipped          = reinterpret_cast<BltClipped_t>(0x004120B0);
static auto GameBlt8Mono              = reinterpret_cast<Blt8Mono_t>(0x00410750);
static auto GameBlt8Trans             = reinterpret_cast<Blt8Trans_t>(0x004109F0);
static auto GameBlt16Mono             = reinterpret_cast<Blt16Mono_t>(0x00411190);
static auto GameBlt16Trans            = reinterpret_cast<Blt16Trans_t>(0x00411DE0);
static auto GameInvalidate            = reinterpret_cast<Invalidate_t>(0x00422D50);
static auto GameW8TextBufferDtor      = reinterpret_cast<TextBufferDtor_t>(0x004F3480);
static auto GameDrawWrappedTextLine   = reinterpret_cast<DrawWrappedTextLine_t>(0x005D0590);
static auto GameDialogTextEntryCtor   = reinterpret_cast<DialogTextEntryCtor_t>(0x005D1050);
static auto GameAreaConfigure         = reinterpret_cast<AreaConfigure_t>(0x005D1640);
static auto GameAreaSelectEntry       = reinterpret_cast<AreaSelectEntry_t>(0x005D1E80);
static auto GameAreaClearSelection    = reinterpret_cast<AreaClearSelection_t>(0x005D1ED0);
static auto GameOpDelete              = reinterpret_cast<OpDelete_t>(0x005E1C10);
static auto GameOpNew                 = reinterpret_cast<OpNew_t>(0x005E1CE0);

// Target addresses to hook in official vanilla Wiz8.exe (GOG/Steam 1.2.4)
static constexpr uintptr_t ADDR_InitializeFontManager        = 0x00407D30;
static constexpr uintptr_t ADDR_StringPixLengthArg           = 0x00406EA0;
static constexpr uintptr_t ADDR_StringNPixLength             = 0x00406F90;
static constexpr uintptr_t ADDR_StringPixLength              = 0x00407010;
static constexpr uintptr_t ADDR_mprintf                      = 0x00407260;
static constexpr uintptr_t ADDR_VarFindFontRightCoordinates  = 0x00407420;
static constexpr uintptr_t ADDR_VarFindFontCenterCoordinates = 0x00407530;
static constexpr uintptr_t ADDR_gprintf                      = 0x00407650;
static constexpr uintptr_t ADDR_gprintfDirty                 = 0x004077D0;
static constexpr uintptr_t ADDR_gprintf_buffer               = 0x00407A10;
static constexpr uintptr_t ADDR_mprintf_buffer               = 0x00407B80;
static constexpr uintptr_t ADDR_W8TextBuffer_UpdateLayout    = 0x004F35B0;
static constexpr uintptr_t ADDR_W8TextBuffer_CopyTextTo      = 0x004F3990;
static constexpr uintptr_t ADDR_ReadNpcSubquote              = 0x0055A1E3;
static constexpr uintptr_t ADDR_ReadNpcSubquote_Ok           = 0x0055A24B;
static constexpr uintptr_t ADDR_ReadNpcSubquote_Fail         = 0x0055A178;
static constexpr uintptr_t ADDR_NpcCtrl_CallCfgCtor          = 0x00000000; // handled by wiz8hy.dll
static constexpr uintptr_t ADDR_NpcCtrl_CallCfgExpand        = 0x00000000;
static constexpr uintptr_t ADDR_NpcCtrl_CallCfgCollapse      = 0x00000000;
static constexpr uintptr_t ADDR_IAT_swprintf                 = 0x005EB188;
static constexpr uintptr_t ADDR_ShowNotice_WordBreak         = 0x0058AE17;
static constexpr uintptr_t ADDR_ShowNotice_BreakYes          = 0x0058AE39;
static constexpr uintptr_t ADDR_ShowNotice_BreakNo           = 0x0058AE2E;
static constexpr uintptr_t ADDR_MeasureWrappedText           = 0x005D0050;
static constexpr uintptr_t ADDR_DrawWrappedText              = 0x005D0770;
static constexpr uintptr_t ADDR_W8DialogTextEntry_Dtor       = 0x005D1020;
static constexpr uint32_t  ADDR_W8DialogTextEntry_Vtable     = 0x005EF894u;
static constexpr uintptr_t ADDR_DialogTextArea_CallEntryCtor = 0x005D1771;
static constexpr uintptr_t ADDR_DialogTextArea_ScrollDown    = 0x005D1AE0;
static constexpr uintptr_t ADDR_DialogTextArea_HitTestEntry  = 0x005D1DD0;
static constexpr uintptr_t ADDR_DialogTextArea_UpdateSelPt   = 0x005D1F20;
static constexpr uintptr_t ADDR_ConfirmDialog_WrapText       = 0x005D2A50;
static constexpr uintptr_t ADDR_g_confirm_dialog_font        = 0x0064FDE8;
static constexpr uintptr_t ADDR_SGPExit_CheckErrorMsg        = 0x00000000;
static constexpr uintptr_t ADDR_SGPExit_CheckErrorMsg_Resume = 0x00000000;
static constexpr uintptr_t ADDR_WndProc_CallQueueWheel       = 0x00000000;
static constexpr uintptr_t ADDR_QueueEvent                   = 0x00401F90;
static constexpr uintptr_t ADDR_MouseHandler                 = 0x00401C70;
static constexpr uintptr_t ADDR_IAT_GetCursorPos             = 0x005EB250;
static constexpr uintptr_t ADDR_IAT_SetCursorPos             = 0x005EB254;
static constexpr uintptr_t ADDR_gzErrorMsg                   = 0x006505AC;
static constexpr uintptr_t ADDR_ghWindow                     = 0x006596CC;
static constexpr uintptr_t ADDR_g_fullscreen                 = 0x00604039;
static constexpr uintptr_t ADDR_gfApplicationActive          = 0x006F0630;
static constexpr uintptr_t ADDR_fResizing                    = 0x00650DBA;

// Main Menu screen hooks & globals in official vanilla Wiz8.exe (1.2.4)
static constexpr uintptr_t ADDR_MainMenuEnter_CallUpdCur     = 0x00000000; // wiz8hy.dll replaces MainMenuScreenEnter
static constexpr uintptr_t ADDR_MainMenuFrame_CallRender     = 0x005BCF71; // CALL 0x004229C0
static constexpr uintptr_t ADDR_MainMenuLeave_CallResetReg   = 0x00000000; // wiz8hy.dll replaces MainMenuScreenLeave
static constexpr uintptr_t ADDR_UpdateHeldItemCursor         = 0x0055EF90;
static constexpr uintptr_t ADDR_RenderFrame                  = 0x004229C0;
static constexpr uintptr_t ADDR_ResetRegions                 = 0x004F1240;
static constexpr uintptr_t ADDR_SGPMouseGetPos               = 0x004284F0;
static constexpr uintptr_t ADDR_IsMessageBoxActive           = 0x00518B20;
static constexpr uintptr_t ADDR_SetFont                      = 0x00407210;
static constexpr uintptr_t ADDR_SetFontObjectPalette16BPP    = 0x00406DC0;
static constexpr uintptr_t ADDR_g_main_menu_selected_item    = 0x0069C4B4;
static constexpr uintptr_t ADDR_g_main_menu_has_save_games   = 0x0069C4BA;
static constexpr uintptr_t ADDR_g_main_menu_dialog           = 0x0069C4C0;
static constexpr uintptr_t ADDR_g_wiz_text_font_secondary    = 0x00683660;
static constexpr uintptr_t ADDR_g_font_palette_white         = 0x0068EE3C;
static constexpr uintptr_t ADDR_g_font_palette_secondary     = 0x0068EE08;
#else
static inline vswprintf_t  GameVswprintf() { return *reinterpret_cast<vswprintf_t*>(0x005EB1F0); }
static inline Malloc_t     GameMalloc()    { return *reinterpret_cast<Malloc_t*>(0x005EB1A0); }
static auto& GameFont12Point1         = *reinterpret_cast<int32_t*>(0x00683A50);
static auto GameFileRead              = reinterpret_cast<FileRead_t>(0x00404F50);
static auto GameLockSurface           = reinterpret_cast<LockSurf_t>(0x00402C40);
static auto GameUnlockSurface         = reinterpret_cast<UnlockSurf_t>(0x00402CE0);
static auto GameSetFontShadow         = reinterpret_cast<SetFontShadow_t>(0x00406D40);
static auto GameGetFontHeight         = reinterpret_cast<GetFontHeight_t>(0x004072A0);
static auto GameGet16BPPColor         = reinterpret_cast<Get16BPP_t>(0x00410560);
static auto GameBltIsClipped          = reinterpret_cast<BltClipped_t>(0x00412160);
static auto GameBlt8Mono              = reinterpret_cast<Blt8Mono_t>(0x00410800);
static auto GameBlt8Trans             = reinterpret_cast<Blt8Trans_t>(0x00410AA0);
static auto GameBlt16Mono             = reinterpret_cast<Blt16Mono_t>(0x00411240);
static auto GameBlt16Trans            = reinterpret_cast<Blt16Trans_t>(0x00411E90);
static auto GameInvalidate            = reinterpret_cast<Invalidate_t>(0x00422E30);
static auto GameW8TextBufferDtor      = reinterpret_cast<TextBufferDtor_t>(0x004F3560);
static auto GameDrawWrappedTextLine   = reinterpret_cast<DrawWrappedTextLine_t>(0x005D0630);
static auto GameDialogTextEntryCtor   = reinterpret_cast<DialogTextEntryCtor_t>(0x005D10F0);
static auto GameAreaConfigure         = reinterpret_cast<AreaConfigure_t>(0x005D16E0);
static auto GameAreaSelectEntry       = reinterpret_cast<AreaSelectEntry_t>(0x005D1F20);
static auto GameAreaClearSelection    = reinterpret_cast<AreaClearSelection_t>(0x005D1F70);
static auto GameOpDelete              = reinterpret_cast<OpDelete_t>(0x005E1CB0);
static auto GameOpNew                 = reinterpret_cast<OpNew_t>(0x005E1D80);

// Target addresses to hook in Wiz8_v128.exe (build 6735/6850)
static constexpr uintptr_t ADDR_StringPixLengthArg           = 0x00406F50;
static constexpr uintptr_t ADDR_StringNPixLength             = 0x00407040;
static constexpr uintptr_t ADDR_StringPixLength              = 0x004070C0;
static constexpr uintptr_t ADDR_mprintf                      = 0x00407310;
static constexpr uintptr_t ADDR_VarFindFontRightCoordinates  = 0x004074D0;
static constexpr uintptr_t ADDR_VarFindFontCenterCoordinates = 0x004075E0;
static constexpr uintptr_t ADDR_gprintf                      = 0x00407700;
static constexpr uintptr_t ADDR_gprintfDirty                 = 0x00407880;
static constexpr uintptr_t ADDR_gprintf_buffer               = 0x00407AC0;
static constexpr uintptr_t ADDR_mprintf_buffer               = 0x00407C30;
static constexpr uintptr_t ADDR_W8TextBuffer_UpdateLayout    = 0x004F3690;
static constexpr uintptr_t ADDR_W8TextBuffer_CopyTextTo      = 0x004F3A70;
static constexpr uintptr_t ADDR_ReadNpcSubquote              = 0x0055A363;
static constexpr uintptr_t ADDR_ReadNpcSubquote_Ok           = 0x0055A3CB;
static constexpr uintptr_t ADDR_ReadNpcSubquote_Fail         = 0x0055A2F8;
static constexpr uintptr_t ADDR_NpcCtrl_CallCfgCtor          = 0x0055E0A2;
static constexpr uintptr_t ADDR_NpcCtrl_CallCfgExpand        = 0x0055E3AA;
static constexpr uintptr_t ADDR_NpcCtrl_CallCfgCollapse      = 0x0055E52C;
static constexpr uintptr_t ADDR_IAT_swprintf                 = 0x005EB188;
static constexpr uintptr_t ADDR_ShowNotice_WordBreak         = 0x0058AF27;
static constexpr uintptr_t ADDR_ShowNotice_BreakYes          = 0x0058AF49;
static constexpr uintptr_t ADDR_ShowNotice_BreakNo           = 0x0058AF3E;
static constexpr uintptr_t ADDR_MeasureWrappedText           = 0x005D00F0;
static constexpr uintptr_t ADDR_DrawWrappedText              = 0x005D0810;
static constexpr uintptr_t ADDR_W8DialogTextEntry_Dtor       = 0x005D10C0;
static constexpr uint32_t  ADDR_W8DialogTextEntry_Vtable     = 0x005EF7E4u;
static constexpr uintptr_t ADDR_DialogTextArea_CallEntryCtor = 0x005D1811;
static constexpr uintptr_t ADDR_DialogTextArea_ScrollDown    = 0x005D1B80;
static constexpr uintptr_t ADDR_DialogTextArea_HitTestEntry  = 0x005D1E70;
static constexpr uintptr_t ADDR_DialogTextArea_UpdateSelPt   = 0x005D1FC0;
static constexpr uintptr_t ADDR_ConfirmDialog_WrapText       = 0x005D2AF0;
static constexpr uintptr_t ADDR_g_confirm_dialog_font        = 0x006501E8;
static constexpr uintptr_t ADDR_SGPExit_CheckErrorMsg        = 0x00401890;
static constexpr uintptr_t ADDR_SGPExit_CheckErrorMsg_Resume = 0x00401895;
static constexpr uintptr_t ADDR_WndProc_CallQueueWheel       = 0x0040151B;
static constexpr uintptr_t ADDR_QueueEvent                   = 0x00401FB0;
static constexpr uintptr_t ADDR_MouseHandler                 = 0x00401C90;
static constexpr uintptr_t ADDR_IAT_GetCursorPos             = 0x005EB250;
static constexpr uintptr_t ADDR_IAT_SetCursorPos             = 0x005EB254;
static constexpr uintptr_t ADDR_gzErrorMsg                   = 0x006509AC;
static constexpr uintptr_t ADDR_ghWindow                     = 0x00659AD4;
static constexpr uintptr_t ADDR_g_fullscreen                 = 0x00604039;
static constexpr uintptr_t ADDR_gfApplicationActive          = 0x006F0A50;
static constexpr uintptr_t ADDR_fResizing                    = 0x006511BE;

// Main Menu screen hooks & globals in Wiz8_v128.exe (build 6735/6850)
static constexpr uintptr_t ADDR_MainMenuEnter_CallUpdCur     = 0x005BCA32; // CALL 0x0055F0D0
static constexpr uintptr_t ADDR_MainMenuFrame_CallRender     = 0x005BCFF1; // CALL 0x00422AA0
static constexpr uintptr_t ADDR_MainMenuLeave_CallResetReg   = 0x005BD095; // CALL 0x004F1320
static constexpr uintptr_t ADDR_UpdateHeldItemCursor         = 0x0055F0D0;
static constexpr uintptr_t ADDR_RenderFrame                  = 0x00422AA0;
static constexpr uintptr_t ADDR_ResetRegions                 = 0x004F1320;
static constexpr uintptr_t ADDR_SGPMouseGetPos               = 0x004285D0;
static constexpr uintptr_t ADDR_IsMessageBoxActive           = 0x00518C30;
static constexpr uintptr_t ADDR_SetFont                      = 0x004072C0;
static constexpr uintptr_t ADDR_SetFontObjectPalette16BPP    = 0x00406E70;
static constexpr uintptr_t ADDR_g_main_menu_selected_item    = 0x0069C8BC;
static constexpr uintptr_t ADDR_g_main_menu_has_save_games   = 0x0069C8C2;
static constexpr uintptr_t ADDR_g_main_menu_dialog           = 0x0069C8C8;
static constexpr uintptr_t ADDR_g_wiz_text_font_secondary    = 0x00683A68;
static constexpr uintptr_t ADDR_g_font_palette_white         = 0x0068F244;
static constexpr uintptr_t ADDR_g_font_palette_secondary     = 0x0068F210;
#endif
static constexpr uint32_t  SURFACE_FRAME_BUFFER              = 0xFFFFFFF2u;

// ---------------------------------------------------------------------------
// Config & Logging
// ---------------------------------------------------------------------------
static wchar_t g_fontFace[64]           = L"PMingLiU";
static wchar_t g_journalFace[64]        = L"PMingLiU";
static wchar_t g_fontFile[MAX_PATH]     = L"";
static wchar_t g_journalFontFile[MAX_PATH] = L"";
static int     g_minCjkPx               = 0; // 0 = auto (12 for Cubic 11, 11 for PMingLiU)
static uint32_t g_journalDoneRGB        = RGB(28, 18, 10);   // Deep espresso black ink
static uint32_t g_journalActiveRGB      = RGB(165, 18, 18);  // Crimson red ink for active quests
static bool    g_enableShadow           = true;
static bool    g_debugLog               = true;
static bool    g_diagTrace              = false;
static LARGE_INTEGER g_diagQpcFreq      = {};
static volatile LONG g_diagGdiCount     = 0;
static double        g_diagGdiMaxMs     = 0.0;
static volatile LONG g_diagFontCalls    = 0;
static double        g_diagFontMaxMs    = 0.0;
static void DiagLog(const char* fmt, ...);

static inline double DiagQpcToMs(LONGLONG delta) {
    return (g_diagQpcFreq.QuadPart > 0)
        ? (static_cast<double>(delta) * 1000.0 / static_cast<double>(g_diagQpcFreq.QuadPart))
        : 0.0;
}
static bool    g_fixExitBeep            = true;
static bool    g_fixMouseScale          = true;
static bool    g_checkUpdate            = true;
static wchar_t g_simCurrentVer[32]      = L"";
static FILE*   g_logFile                = nullptr;
static HANDLE  g_hPrivateFontMain       = nullptr;
static HANDLE  g_hPrivateFontJournal    = nullptr;
static bool    g_loggedSelectedFace     = false;

static void LogMsg(const char* fmt, ...) {
    if (!g_debugLog) return;
    if (!g_logFile) {
        fopen_s(&g_logFile, "wiz8_zh_tw.log", "w");
    }
    if (!g_logFile) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_logFile, fmt, ap);
    va_end(ap);
    fprintf(g_logFile, "\n");
    fflush(g_logFile);
}

static uint32_t ParseHexRGB(const wchar_t* hex, uint32_t fallback) {
    if (!hex || !hex[0]) return fallback;
    if (hex[0] == L'#') ++hex;
    unsigned int val = 0;
    if (swscanf_s(hex, L"%x", &val) == 1) {
        return RGB((val >> 16) & 0xFF, (val >> 8) & 0xFF, val & 0xFF);
    }
    return fallback;
}

static HANDLE LoadPrivateFontFromFile(HMODULE hMod, const wchar_t* relPath) {
    if (!relPath || !relPath[0]) return nullptr;
    std::vector<std::wstring> candidates;
    candidates.push_back(relPath);
    wchar_t modPath[MAX_PATH] = {};
    if (GetModuleFileNameW(hMod, modPath, MAX_PATH) > 0) {
        std::wstring dir(modPath);
        size_t sl = dir.find_last_of(L"\\/");
        if (sl != std::wstring::npos) {
            candidates.push_back(dir.substr(0, sl + 1) + relPath);
        }
    }

    FILE* fp = nullptr;
    std::wstring opened;
    for (const auto& p : candidates) {
        if (_wfopen_s(&fp, p.c_str(), L"rb") == 0 && fp) {
            opened = p;
            break;
        }
    }
    if (!fp) {
        LogMsg("WARNING: Private font file not found: %ls (falling back to system font)", relPath);
        return nullptr;
    }

    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    std::vector<uint8_t> buf;
    if (sz > 0) {
        buf.resize(static_cast<size_t>(sz));
        size_t rd = fread(buf.data(), 1, buf.size(), fp);
        buf.resize(rd);
    }
    fclose(fp);
    if (buf.empty()) return nullptr;

    DWORD numFonts = 0;
    HANDLE h = AddFontMemResourceEx(buf.data(), static_cast<DWORD>(buf.size()), nullptr, &numFonts);
    if (h) {
        LogMsg("Loaded private font in memory: %ls (%zu bytes, %lu faces)", opened.c_str(), buf.size(), numFonts);
    } else {
        LogMsg("WARNING: AddFontMemResourceEx failed for %ls (err=%lu)", opened.c_str(), GetLastError());
    }
    return h;
}

static void LoadConfig(HMODULE hMod) {
    wchar_t iniPath[MAX_PATH] = {};
    GetFullPathNameW(L"wiz8_zh_tw.ini", MAX_PATH, iniPath, nullptr);
    GetPrivateProfileStringW(L"Font", L"FaceName", L"PMingLiU", g_fontFace, 64, iniPath);
    GetPrivateProfileStringW(L"Font", L"FontFile", L"", g_fontFile, MAX_PATH, iniPath);
    g_minCjkPx = static_cast<int>(GetPrivateProfileIntW(L"Font", L"MinPx", 0, iniPath));
    GetPrivateProfileStringW(L"Journal", L"FaceName", L"PMingLiU", g_journalFace, 64, iniPath);
    GetPrivateProfileStringW(L"Journal", L"FontFile", L"", g_journalFontFile, MAX_PATH, iniPath);
    wchar_t hexBuf[32] = {};
    GetPrivateProfileStringW(L"Journal", L"DoneColor", L"1C120A", hexBuf, 32, iniPath);
    g_journalDoneRGB = ParseHexRGB(hexBuf, RGB(28, 18, 10));
    GetPrivateProfileStringW(L"Journal", L"ActiveColor", L"A51212", hexBuf, 32, iniPath);
    g_journalActiveRGB = ParseHexRGB(hexBuf, RGB(165, 18, 18));
    g_enableShadow  = GetPrivateProfileIntW(L"Font", L"Shadow", 1, iniPath) != 0;
    g_debugLog      = GetPrivateProfileIntW(L"Debug", L"Log", 1, iniPath) != 0;
    g_diagTrace     = GetPrivateProfileIntW(L"Debug", L"DiagTrace", 0, iniPath) != 0;
    g_fixExitBeep   = GetPrivateProfileIntW(L"Fixes", L"SuppressExitErrorBeep", 1, iniPath) != 0;
    g_fixMouseScale = GetPrivateProfileIntW(L"Fixes", L"ScaleMouseCursor", 1, iniPath) != 0;
    g_checkUpdate   = GetPrivateProfileIntW(L"Update", L"CheckUpdate", 1, iniPath) != 0;
    GetPrivateProfileStringW(L"Debug", L"SimulateCurrentVersion", L"", g_simCurrentVer, 32, iniPath);

    if (g_fontFile[0]) {
        g_hPrivateFontMain = LoadPrivateFontFromFile(hMod, g_fontFile);
        if (!g_hPrivateFontMain) {
            wcscpy_s(g_fontFace, L"PMingLiU");
        }
    }
    if (g_journalFontFile[0]) {
        if (_wcsicmp(g_journalFontFile, g_fontFile) == 0 && g_hPrivateFontMain) {
            g_hPrivateFontJournal = g_hPrivateFontMain;
        } else {
            g_hPrivateFontJournal = LoadPrivateFontFromFile(hMod, g_journalFontFile);
            if (!g_hPrivateFontJournal) {
                wcscpy_s(g_journalFace, L"PMingLiU");
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Glyph Cache & GDI Rasterizer
// ---------------------------------------------------------------------------
struct CachedGlyph {
    int width;      // bitmap width
    int height;     // bitmap height
    int advance;    // horizontal advance in pixels
    int offsetY;    // vertical offset relative to y
    bool isAlpha;   // true = 0..255 grayscale alpha, false = 0/1 crisp bitmap
    std::vector<uint8_t> bits;
};

static CRITICAL_SECTION g_cacheCS;
static HDC     g_memDC  = nullptr;
static HBITMAP g_dibBmp = nullptr;
static void*   g_dibBits = nullptr;
static constexpr int DIB_SIZE = 64;

static std::unordered_map<int, HFONT>       g_hfonts;
static std::unordered_map<uint32_t, CachedGlyph> g_glyphCache;

struct FontColorProfile {
    uint8_t fgIndex;
    uint8_t shadowIndex;
    bool    hasShadow;
    bool    isDarkInkFont;
    int     inkedMinY;
    int     inkedMaxY;
    int     inkedHeight;
};
static std::unordered_map<SGPVObject*, FontColorProfile> g_colorProfiles;

static inline bool IsCustomUnicodeChar(uint16_t ch) {
    // Keep ASCII/Latin-1 (<= 0xFF) and spell targeting icons (0xFFF0..0xFFF4) native .sti
    if (ch <= 0x00FF) return false;
    if (ch >= 0xFFF0 && ch <= 0xFFF4) return false;
    return true;
}

static inline int16_t GetNativeGlyphIndex(uint16_t siChar) {
    if (!pFManager || !pFManager->pTranslationTable) return 0;
    uint16_t count = pFManager->pTranslationTable->usNumberOfSymbols;
    uint16_t* tbl  = pFManager->pTranslationTable->DynamicArrayOf16BitValues;
    for (uint16_t i = 0; i < count; ++i) {
        if (tbl[i] == siChar) return static_cast<int16_t>(i);
    }
    return 0;
}

static inline int GetNativeCharWidth(SGPVObject* vobj, int16_t idx) {
    if (!vobj || !vobj->pETRLEObject) return 0;
    const ETRLEObject& e = vobj->pETRLEObject[idx];
    return static_cast<int>(e.usWidth) + static_cast<int>(e.sOffsetX);
}

static inline int GetNativeFontHeight(int32_t fontIdx) {
    if (fontIdx < 0 || fontIdx >= 25 || !FontObjs[fontIdx] || !FontObjs[fontIdx]->pETRLEObject) {
        return 12;
    }
    const ETRLEObject& e = FontObjs[fontIdx]->pETRLEObject[0];
    int h = static_cast<int>(e.usHeight) + static_cast<int>(e.sOffsetY);
    return (h > 4 && h < 48) ? h : 12;
}

// Inspect glyph 0 ('A') of an SGP font to determine its brightest foreground palette index
// AND its true inked vertical bounds (excluding transparent line-spacing padding like journal_font.sti)
static FontColorProfile AnalyzeFontPalette(SGPVObject* vobj) {
    auto it = g_colorProfiles.find(vobj);
    if (it != g_colorProfiles.end()) return it->second;

    FontColorProfile prof{ 1, 0, false, false, 0, 11, 12 };
    if (vobj && vobj->pPixData && vobj->pETRLEObject && vobj->pPaletteEntry) {
        uint32_t hist[256] = {};
        const ETRLEObject& e = vobj->pETRLEObject[0]; // 'A'
        const uint8_t* src = vobj->pPixData + e.uiDataOffset;
        const uint8_t* end = src + e.uiDataLength;
        int rows = 0;
        int minRow = 9999;
        int maxRow = -1;
        while (src < end && rows < e.usHeight) {
            uint8_t cl = *src++;
            if (cl == 0) {
                ++rows;
            } else if (cl & 0x80) {
                // transparent run
            } else {
                if (rows < minRow) minRow = rows;
                if (rows > maxRow) maxRow = rows;
                for (int k = 0; k < cl && src < end; ++k) {
                    hist[*src++]++;
                }
            }
        }
        if (maxRow >= minRow) {
            prof.inkedMinY   = minRow + e.sOffsetY;
            prof.inkedMaxY   = maxRow + e.sOffsetY;
            prof.inkedHeight = maxRow - minRow + 1;
        } else {
            prof.inkedMinY   = e.sOffsetY;
            prof.inkedMaxY   = e.sOffsetY + e.usHeight - 1;
            prof.inkedHeight = e.usHeight;
        }
        // Check max RGB brightness in glyph 'A' to distinguish light-on-dark UI fonts
        // from dark-ink-on-parchment fonts (like journal_font.sti, whose max channel is ~172 tan)
        int maxChan = 0;
        for (int i = 1; i < 256; ++i) {
            if (hist[i] == 0) continue;
            int r = vobj->pPaletteEntry[i].peRed;
            int g = vobj->pPaletteEntry[i].peGreen;
            int b = vobj->pPaletteEntry[i].peBlue;
            int m = (r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b);
            if (m > maxChan) maxChan = m;
        }

        // journal_font.sti is uniquely identified by canvas height 28 with inked height <= 14
        // (and max RGB <= 215, since its brightest pixel is parchment tan 202,165,108).
        bool isJournalFont = (e.usHeight == 28 && prof.inkedHeight <= 14) || (maxChan < 190);

        if (isJournalFont) {
            // Dark-ink font (e.g., Journal parchment): pick the darkest frequent ink index!
            prof.isDarkInkFont = true;
            int bestDarkIdx = 1;
            int bestDarkScore = -999999;
            for (int i = 1; i < 256; ++i) {
                if (hist[i] == 0) continue;
                int r = vobj->pPaletteEntry[i].peRed;
                int g = vobj->pPaletteEntry[i].peGreen;
                int b = vobj->pPaletteEntry[i].peBlue;
                int luma = r * 3 + g * 6 + b;
                // Prefer darkest pixels with highest frequency (e.g. index 102 dark espresso or 117 black)
                int score = (2550 - luma) + static_cast<int>(hist[i]) * 120;
                if (score > bestDarkScore) {
                    bestDarkScore = score;
                    bestDarkIdx = i;
                }
            }
            prof.fgIndex = static_cast<uint8_t>(bestDarkIdx);
            prof.hasShadow = false;
            LogMsg("Detected Journal dark-ink font: vobj=%p sh=%u inkedH=%d fgIdx=%u maxChan=%d",
                   vobj, e.usHeight, prof.inkedHeight, prof.fgIndex, maxChan);
        } else {
            // Standard light-on-dark UI font: pick the brightest foreground pixel
            int bestIdx = 1;
            int bestScore = -1;
            int darkIdx = 0;
            int darkLuma = 999999;
            for (int i = 1; i < 256; ++i) {
                if (hist[i] == 0) continue;
                int r = vobj->pPaletteEntry[i].peRed;
                int g = vobj->pPaletteEntry[i].peGreen;
                int b = vobj->pPaletteEntry[i].peBlue;
                int luma = r * 3 + g * 6 + b;
                int score = luma * 4 + static_cast<int>(hist[i]);
                if (score > bestScore) {
                    bestScore = score;
                    bestIdx = i;
                }
                if (luma < darkLuma && luma < 400) {
                    darkLuma = luma;
                    darkIdx = i;
                }
            }
            prof.fgIndex = static_cast<uint8_t>(bestIdx);
            if (darkIdx > 0 && darkIdx != bestIdx) {
                prof.shadowIndex = static_cast<uint8_t>(darkIdx);
                prof.hasShadow = true;
            }
        }
    }
    g_colorProfiles[vobj] = prof;
    return prof;
}

static void EnsureGdiInitialized() {
    if (g_memDC) return;
    g_memDC = CreateCompatibleDC(nullptr);
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = DIB_SIZE;
    bmi.bmiHeader.biHeight      = -DIB_SIZE; // top-down
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    g_dibBmp = CreateDIBSection(g_memDC, &bmi, DIB_RGB_COLORS, &g_dibBits, nullptr, 0);
    SelectObject(g_memDC, g_dibBmp);
    SetBkMode(g_memDC, TRANSPARENT);
    SetTextColor(g_memDC, RGB(255, 255, 255));
}

struct FontRefMetrics {
    int refMinY;
    int refMaxY;
};
static std::unordered_map<int, FontRefMetrics> g_fontRefMetrics;

static inline bool IsCubicFontName(const wchar_t* face) {
    if (!face) return false;
    return (wcsstr(face, L"Cubic") != nullptr) || (wcsstr(face, L"cubic") != nullptr) ||
           (wcsstr(face, L"俐方體") != nullptr);
}

static inline int GetMinPxForFace(const wchar_t* face) {
    if (g_minCjkPx >= 10 && g_minCjkPx <= 16) return g_minCjkPx;
    // Cubic 11 maps 1:1 to its native 11x11 pixel grid at CreateFontW(-12, ...)
    if (IsCubicFontName(face)) return 12;
    return 11;
}

static inline int GetTargetCjkPx(int32_t fontIdx, int nativeH, const FontColorProfile& prof) {
    int minPx = GetMinPxForFace(g_fontFace);
    if (fontIdx == 16) return minPx;
    int baseH = (prof.inkedHeight > 4 && prof.inkedHeight <= nativeH) ? prof.inkedHeight : nativeH;
    int px = (baseH <= 10) ? minPx : (baseH + 1);
    if (px < minPx) px = minPx;
    if (px > 22) px = 22;
    return px;
}

static HFONT GetOrCreateHFont(int px, bool isJournal, bool forceFallback = false) {
    if (px < 8) px = 8;
    if (px > 28) px = 28;
    int key = px | (isJournal ? 0x1000 : 0) | (forceFallback ? 0x2000 : 0);
    auto it = g_hfonts.find(key);
    if (it != g_hfonts.end()) return it->second;

    const wchar_t* face = forceFallback ? L"PMingLiU" : (isJournal ? g_journalFace : g_fontFace);
    bool isPixelCustom = !forceFallback && IsCubicFontName(face);
    DWORD charset = forceFallback ? CHINESEBIG5_CHARSET : DEFAULT_CHARSET;
    int weight = (!isJournal && !isPixelCustom && px >= 16) ? FW_BOLD : FW_NORMAL;

    HFONT hf = CreateFontW(
        -px, 0, 0, 0,
        weight,
        FALSE, FALSE, FALSE,
        charset,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        NONANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        face
    );
    g_hfonts[key] = hf;
    return hf;
}

static FontRefMetrics GetFontRefBox(int px, bool isJournal, bool forceFallback, HFONT hf) {
    int key = px | (isJournal ? 0x1000 : 0) | (forceFallback ? 0x2000 : 0);
    auto it = g_fontRefMetrics.find(key);
    if (it != g_fontRefMetrics.end()) return it->second;

    HGDIOBJ oldFont = SelectObject(g_memDC, hf);
    if (!g_loggedSelectedFace && !forceFallback && !isJournal) {
        g_loggedSelectedFace = true;
        wchar_t actualFace[64] = {};
        GetTextFaceW(g_memDC, 64, actualFace);
        LogMsg("Active CJK GDI face: requested=%ls actual=%ls px=%d", g_fontFace, actualFace, px);
    }

    wchar_t refCh = L'國';
    std::memset(g_dibBits, 0, DIB_SIZE * DIB_SIZE * 4);
    SIZE sz = {};
    GetTextExtentPoint32W(g_memDC, &refCh, 1, &sz);
    TextOutW(g_memDC, 0, 0, &refCh, 1);
    GdiFlush();
    SelectObject(g_memDC, oldFont);

    int w = (sz.cx > 0 && sz.cx <= DIB_SIZE) ? sz.cx : px;
    int h = (sz.cy > 0 && sz.cy <= DIB_SIZE) ? sz.cy : px;
    const uint32_t* pixels = static_cast<const uint32_t*>(g_dibBits);
    int minY = h, maxY = -1;
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            if ((pixels[row * DIB_SIZE + col] & 0x00FFFFFF) != 0) {
                if (row < minY) minY = row;
                if (row > maxY) maxY = row;
            }
        }
    }
    FontRefMetrics m;
    if (maxY >= minY) {
        m.refMinY = minY;
        m.refMaxY = maxY;
    } else {
        m.refMinY = 0;
        m.refMaxY = (h >= 2) ? (h - 2) : 0;
    }
    g_fontRefMetrics[key] = m;
    return m;
}

static const CachedGlyph& GetCachedGlyph(int32_t fontIdx, int fontHeight, const FontColorProfile& prof, wchar_t ch) {
    bool isJournal = prof.isDarkInkFont;
    const wchar_t* activeFace = isJournal ? g_journalFace : g_fontFace;
    int px = isJournal ? 12 : GetTargetCjkPx(fontIdx, fontHeight, prof);

    uint32_t key = (static_cast<uint32_t>((fontIdx & 0x7F) | (isJournal ? 0x80 : 0)) << 16) | static_cast<uint16_t>(ch);
    auto it = g_glyphCache.find(key);
    if (it != g_glyphCache.end()) return it->second;

    EnsureGdiInitialized();
    bool useFallback = false;
    HFONT hf = GetOrCreateHFont(px, isJournal, false);
    HGDIOBJ oldFont = SelectObject(g_memDC, hf);

    // Per-glyph fallback to PMingLiU if a custom font (e.g. Cubic 11) lacks this character
    if (_wcsicmp(activeFace, L"PMingLiU") != 0 && _wcsicmp(activeFace, L"MingLiU") != 0) {
        WORD gid = 0xFFFF;
        if (GetGlyphIndicesW(g_memDC, &ch, 1, &gid, GGI_MARK_NONEXISTING_GLYPHS) == 1 &&
            (gid == 0 || gid == 0xFFFF)) {
            useFallback = true;
            SelectObject(g_memDC, oldFont);
            hf = GetOrCreateHFont(isJournal ? 12 : ((px <= 12) ? 11 : px), isJournal, true);
            oldFont = SelectObject(g_memDC, hf);
        }
    }

    std::memset(g_dibBits, 0, DIB_SIZE * DIB_SIZE * 4);
    LARGE_INTEGER gdiT0 = {};
    if (g_diagTrace) QueryPerformanceCounter(&gdiT0);
    SIZE sz = {};
    GetTextExtentPoint32W(g_memDC, &ch, 1, &sz);
    TextOutW(g_memDC, 0, 0, &ch, 1);
    GdiFlush();
    if (g_diagTrace) {
        LARGE_INTEGER gdiT1 = {};
        QueryPerformanceCounter(&gdiT1);
        double ms = DiagQpcToMs(gdiT1.QuadPart - gdiT0.QuadPart);
        InterlockedIncrement(&g_diagGdiCount);
        if (ms > g_diagGdiMaxMs) g_diagGdiMaxMs = ms;
        if (ms >= 5.0) {
            DiagLog("GDI_SLOW ch=U+%04X px=%d dt=%.2fms", static_cast<unsigned int>(ch), px, ms);
        }
    }
    SelectObject(g_memDC, oldFont);

    int w = sz.cx;
    int h = sz.cy;
    if (w < 1) w = px;
    if (w > DIB_SIZE) w = DIB_SIZE;
    if (h < 1) h = px;
    if (h > DIB_SIZE) h = DIB_SIZE;

    CachedGlyph g;
    g.width   = w;
    g.height  = h;
    g.isAlpha = false;
    g.bits.resize(w * h);

    const uint32_t* pixels = static_cast<const uint32_t*>(g_dibBits);
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            uint32_t p = pixels[row * DIB_SIZE + col];
            g.bits[row * w + col] = ((p & 0x00FFFFFF) != 0) ? 1 : 0;
        }
    }

    // Measure actual inked vertical box of this font (via '國') so ANY font
    // (PMingLiU 0..9, Cubic 11 1..11, etc.) aligns cleanly with native English baselines.
    int refPx = useFallback ? (isJournal ? 12 : ((px <= 12) ? 11 : px)) : px;
    FontRefMetrics ref = GetFontRefBox(refPx, isJournal, useFallback, hf);
    int refH = ref.refMaxY - ref.refMinY + 1;
    int refMid = (ref.refMinY + ref.refMaxY) / 2;
    int inkedMid = (prof.inkedMinY + prof.inkedMaxY) / 2;
    int offY = inkedMid - refMid;
    if (offY + ref.refMaxY > prof.inkedMaxY && prof.inkedMaxY >= (refH - 1)) {
        offY = prof.inkedMaxY - ref.refMaxY;
    }
    if (offY + ref.refMinY < 0) {
        offY = -ref.refMinY;
    }
    g.offsetY = offY;

    // Compact horizontal advance: Cubic 11 at px=12 has 1px blank left & right (sz.cx=13),
    // so w-1=12 gives a clean 1px inter-character gap; PMingLiU uses w (or w+1 for >=13px titles).
    if (!useFallback && IsCubicFontName(activeFace) && px == 12 && w == 13) {
        g.advance = 12;
    } else {
        g.advance = (!isJournal && px >= 13) ? (w + 1) : w;
    }

    auto res = g_glyphCache.emplace(key, std::move(g));
    return res.first->second;
}

struct PixelFormat16 {
    bool initialized;
    bool is565;
    uint16_t alphaMask;
};
static PixelFormat16 g_pf16 = { false, false, 0 };

static inline void EnsurePixelFormat16() {
    if (g_pf16.initialized) return;
    uint16_t pureGreen = GameGet16BPPColor(RGB(0, 255, 0));
    uint16_t pureWhite = GameGet16BPPColor(RGB(255, 255, 255));
    g_pf16.is565     = ((pureGreen & 0x07E0) == 0x07E0);
    g_pf16.alphaMask = g_pf16.is565 ? 0 : (pureWhite & 0x8000);
    g_pf16.initialized = true;
}

static inline uint16_t BlendPixel16(uint16_t dst, uint16_t fg, uint8_t alpha) {
    if (alpha >= 250) return fg;
    if (alpha == 0) return dst;
    EnsurePixelFormat16();
    uint32_t a = alpha;
    uint32_t inv = 255 - a;
    if (g_pf16.is565) {
        uint32_t dR = (dst >> 11) & 31, dG = (dst >> 5) & 63, dB = dst & 31;
        uint32_t fR = (fg  >> 11) & 31, fG = (fg  >> 5) & 63, fB = fg  & 31;
        uint32_t oR = (dR * inv + fR * a + 127) / 255;
        uint32_t oG = (dG * inv + fG * a + 127) / 255;
        uint32_t oB = (dB * inv + fB * a + 127) / 255;
        return static_cast<uint16_t>((oR << 11) | (oG << 5) | oB);
    } else {
        uint32_t dR = (dst >> 10) & 31, dG = (dst >> 5) & 31, dB = dst & 31;
        uint32_t fR = (fg  >> 10) & 31, fG = (fg  >> 5) & 31, fB = fg  & 31;
        uint32_t oR = (dR * inv + fR * a + 127) / 255;
        uint32_t oG = (dG * inv + fG * a + 127) / 255;
        uint32_t oB = (dB * inv + fB * a + 127) / 255;
        return static_cast<uint16_t>(g_pf16.alphaMask | (oR << 10) | (oG << 5) | oB);
    }
}

static void BlitGlyph16(
    uint16_t* pDestBuf, uint32_t pitchBytes,
    int32_t x, int32_t y,
    const CachedGlyph& g,
    const SGPRect* clip,
    uint16_t fgColor, uint16_t shadowColor, bool drawShadow)
{
    if (!pDestBuf || pitchBytes == 0) return;
    int32_t cL = clip ? clip->iLeft   : 0;
    int32_t cT = clip ? clip->iTop    : 0;
    int32_t cR = clip ? clip->iRight  : 640;
    int32_t cB = clip ? clip->iBottom : 480;

    int32_t baseY = y + g.offsetY;

    if (g.isAlpha) {
        for (int row = 0; row < g.height; ++row) {
            int32_t dy = baseY + row;
            if (dy < cT || dy >= cB) continue;
            uint16_t* dstRow = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(pDestBuf) + dy * pitchBytes);
            const uint8_t* srcRow = &g.bits[row * g.width];
            for (int col = 0; col < g.width; ++col) {
                uint8_t a = srcRow[col];
                if (a < 16) continue;
                int32_t dx = x + col;
                if (dx >= cL && dx < cR) {
                    dstRow[dx] = BlendPixel16(dstRow[dx], fgColor, a);
                }
            }
        }
        return;
    }

    // Pass 1: optional 1px drop shadow (+1, +1)
    if (drawShadow && g_enableShadow) {
        for (int row = 0; row < g.height; ++row) {
            int32_t dy = baseY + row + 1;
            if (dy < cT || dy >= cB) continue;
            uint16_t* dstRow = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(pDestBuf) + dy * pitchBytes);
            const uint8_t* srcRow = &g.bits[row * g.width];
            for (int col = 0; col < g.width; ++col) {
                if (!srcRow[col]) continue;
                int32_t dx = x + col + 1;
                if (dx >= cL && dx < cR) {
                    dstRow[dx] = shadowColor;
                }
            }
        }
    }

    // Pass 2: foreground pixels
    for (int row = 0; row < g.height; ++row) {
        int32_t dy = baseY + row;
        if (dy < cT || dy >= cB) continue;
        uint16_t* dstRow = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(pDestBuf) + dy * pitchBytes);
        const uint8_t* srcRow = &g.bits[row * g.width];
        for (int col = 0; col < g.width; ++col) {
            if (!srcRow[col]) continue;
            int32_t dx = x + col;
            if (dx >= cL && dx < cR) {
                dstRow[dx] = fgColor;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Hooked SGP Font Functions
// ---------------------------------------------------------------------------
// Fan-Patch 1.28 In-Game Options Page 5 Localization
// (Wiz8.dll passes hardcoded UTF-16 English strings directly to SGP text APIs)
// ---------------------------------------------------------------------------
static DWORD g_fpOptionsPage5Tick = 0;

static const wchar_t* TranslateFanPatchOptionsText(const wchar_t* str) {
    if (!str || !*str) return str;
    // O(1) fast-path: skip strings already starting with non-ASCII (e.g. CJK)
    uint16_t c0 = static_cast<uint16_t>(str[0]);
    if (c0 < 0x20 || c0 >= 0x80) return str;

    struct FpEntry { const wchar_t* en; const wchar_t* zh; };
    static const FpEntry kUniqueEntries[] = {
        { L"Inventory hotkeys",                             L"背包快捷鍵" },
        { L"WASD (Orachin)",                                L"WASD 快捷鍵" },
        { L"Portrait Selection",                            L"角色頭像選擇" },
        { L"Depends on race and gender",                    L"依種族與性別限定" },
        { L"Additional spellbook features",                 L"法術書輔助功能" },
        { L"Hotkeys only",                                  L"僅啟用快捷鍵" },
        { L"Auto select most frequently used power lvl",    L"自動選取最常用法術威力" },
        { L"Auto select highest \"green\" power lvl",       L"自動選取最高「綠色」威力" },
        { L"Auto select highest \"yellow\" power lvl",      L"自動選取最高「黃色」威力" },
        { L"Auto select highest \"orange\" power lvl",      L"自動選取最高「橘色」威力" },
        { L"Transparent radar and Party Formation",         L"透明雷達與隊伍陣型" },
        { L"Monster animation speed",                       L"怪物動畫速度" },
        { L"Additional acceleration combat speed",          L"額外戰鬥加速" },
        { L"Very fast",                                     L"極速" },
        { L"Very fast + no sound delay",                    L"極速＋無音效延遲" },
        { L"Alternative colors in the store",               L"商店物品分類配色" },
        { L"filter items by buttons on products",           L"依分類按鈕高亮" },
        { L"Simplified (Orachin)",                          L"簡約配色" },
        { L"Rainbow (improved)",                            L"彩虹配色（改良版）" },
        { L"Dialogue with NPC",                             L"NPC 對話顯示" },
        { L"Color differentiation of keywords",             L"關鍵字色彩區分" },
        { L"Dont show non-existent keywords",               L"隱藏無效關鍵字" },
        { L"Hotkeys for selecting spells",                  L"法術選擇快捷鍵" },
        { L"W/S spell selection, A/D clockwise",            L"W/S 選法術，A/D 順時針" },
        { L"E/C spell selection, DW\\W, A\\D, S\\DS",       L"E/C 選法術，DW\\W、A\\D、S\\DS" },
        { L"Mouse wheel spell select.,F\\W,A\\E,S\\D",      L"滾輪選法術，F\\W、A\\E、S\\D" },
        { L"W/S spell selection, Q\\E, A\\D, Z\\C",         L"W/S 選法術，Q\\E、A\\D、Z\\C" },
        { L"Auto save battle",                              L"戰鬥自動存檔" },
        // wiz8-widescreen added Video & Experimental options
        { L"View distance",                                 L"視距" },
        { L"Unlimited",                                     L"無上限" },
        { L"Display mode",                                  L"顯示模式" },
        { L"Borderless window",                             L"無邊框視窗" },
        { L"Fullscreen",                                    L"全螢幕" },
        { L"Resolution",                                    L"解析度" },
        { L"Not supported by the monitor.",                 L"螢幕不支援此解析度。" },
        { L"Frame rate limit",                              L"幀率上限" },
        { L"HUD width",                                     L"介面寬度" },
        { L"Experimental",                                  L"實驗功能" },
        { L"Animated Main Menu",                            L"主選單動態背景" },
        { L"Map Mouse Controls",                            L"現代化地圖滑鼠操作" },
        { L"Original Bug Fixes",                            L"原版錯誤修正" },
        { L"Alternative Game Tick",                         L"幀率解耦（修正高幀數爬坡／移動）" },
        { L"Restore Missing Skies",                         L"補齊缺失天空" },
        { L"Skip Exit Advertisement",                       L"跳過離開廣告畫面" },
        { L"These features are off by default, may change, and may be removed in a later version.",
          L"這些功能預設關閉，未來版本可能變動或移除。" },
    };

    for (const auto& e : kUniqueEntries) {
        if (e.en[0] == str[0] && wcscmp(str, e.en) == 0) {
            g_fpOptionsPage5Tick = GetTickCount();
            return e.zh;
        }
    }

    // Resolution list items ending with " (Desktop)" or " (desktop)" (e.g. "1920 x 1080 (Desktop)")
    if (c0 >= L'1' && c0 <= L'9') {
        size_t len = wcslen(str);
        if (len > 10 && len < 110 &&
            (wcscmp(str + len - 10, L" (Desktop)") == 0 ||
             wcscmp(str + len - 10, L" (desktop)") == 0)) {
            thread_local wchar_t s_resDesktopBuf[128];
            std::wmemcpy(s_resDesktopBuf, str, len - 10);
            wcscpy_s(s_resDesktopBuf + (len - 10), 128 - (len - 10), L" (桌面)");
            g_fpOptionsPage5Tick = GetTickCount();
            return s_resDesktopBuf;
        }
    }

    // Short/generic option values: only translate while custom Options pages are actively being drawn
    if (g_fpOptionsPage5Tick != 0 && (GetTickCount() - g_fpOptionsPage5Tick) < 2000u) {
        static const FpEntry kContextEntries[] = {
            { L"Original", L"原版" },
            { L"Expanded", L"擴充版 WASD 快捷鍵" },
            { L"Default",  L"預設（全部可選）" },
            { L"No",       L"關閉" },
            { L"Without",  L"關閉" },
            { L"Rainbow",  L"彩虹配色" },
            { L"Window",   L"視窗模式" },
            { L"Other",    L"其他" },
            { L"Auto",     L"自動" },
        };
        for (const auto& e : kContextEntries) {
            if (e.en[0] == str[0] && wcscmp(str, e.en) == 0) {
                return e.zh;
            }
        }
    }

    return str;
}

// ---------------------------------------------------------------------------
static int16_t MeasureStringN(const wchar_t* str, uint32_t maxCount, int32_t useFont) {
    if (!str || useFont < 0 || useFont >= 25 || !FontObjs[useFont]) return 0;
    const wchar_t* mapped = TranslateFanPatchOptionsText(str);
    if (mapped != str) {
        str = mapped;
        maxCount = 0xFFFFFFFFu;
    }
    SGPVObject* vobj = FontObjs[useFont];
    int fontH = GetNativeFontHeight(useFont);
    FontColorProfile prof = AnalyzeFontPalette(vobj);
    uint32_t total = 0;
    uint32_t count = 0;

    EnterCriticalSection(&g_cacheCS);
    while (*str != L'\0' && count < maxCount) {
        uint16_t ch = static_cast<uint16_t>(*str++);
        if (prof.isDarkInkFont || IsCustomUnicodeChar(ch)) {
            total += GetCachedGlyph(useFont, fontH, prof, ch).advance;
        } else {
            int16_t idx = GetNativeGlyphIndex(ch);
            total += GetNativeCharWidth(vobj, idx);
        }
        ++count;
    }
    LeaveCriticalSection(&g_cacheCS);
    return static_cast<int16_t>(total);
}

static int16_t __cdecl Hook_StringPixLength(wchar_t* str, int32_t useFont) {
    return MeasureStringN(str, 0xFFFFFFFFu, useFont);
}

static int16_t __cdecl Hook_StringNPixLength(wchar_t* str, uint32_t maxCount, int32_t useFont) {
    return MeasureStringN(str, maxCount, useFont);
}

static int16_t __cdecl Hook_StringPixLengthArg(int32_t useFont, uint32_t charCount, wchar_t* fmt, ...) {
    if (!fmt) return 0;
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);
    return MeasureStringN(buf, charCount, useFont);
}

static void __cdecl Hook_VarFindFontRightCoordinates(
    int16_t sLeft, int16_t sTop, int16_t sWidth, int16_t sHeight,
    int32_t iFontIndex, int16_t* psNewX, int16_t* psNewY, wchar_t* fmt, ...)
{
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);
    int16_t pixLen = MeasureStringN(buf, 0xFFFFFFFFu, iFontIndex);
    int16_t fontH  = static_cast<int16_t>(GetNativeFontHeight(iFontIndex));
    *psNewX = static_cast<int16_t>((sWidth - pixLen) + sLeft);
    *psNewY = static_cast<int16_t>(((sHeight - fontH) / 2) + sTop);
}

static void __cdecl Hook_VarFindFontCenterCoordinates(
    int16_t sLeft, int16_t sTop, int16_t sWidth, int16_t sHeight,
    int32_t iFontIndex, int16_t* psNewX, int16_t* psNewY, wchar_t* fmt, ...)
{
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);
    int16_t pixLen = MeasureStringN(buf, 0xFFFFFFFFu, iFontIndex);
    int16_t fontH  = static_cast<int16_t>(GetNativeFontHeight(iFontIndex));
    *psNewX = static_cast<int16_t>(((sWidth - pixLen + 1) / 2) + sLeft);
    *psNewY = static_cast<int16_t>(((sHeight - fontH) / 2) + sTop);
}

static inline bool IsLightColor16(uint16_t c) {
    EnsurePixelFormat16();
    if (g_pf16.is565) {
        int r = (c >> 11) & 31;
        int g = (c >> 5) & 63;
        int b = c & 31;
        return (r * 3 + (g >> 1) * 6 + b) > 160;
    } else {
        int r = (c >> 10) & 31;
        int g = (c >> 5) & 31;
        int b = c & 31;
        return (r * 3 + g * 6 + b) > 160;
    }
}

static void RenderStringToBuffer(
    uint8_t* pDestBuf, uint32_t pitchBytes,
    int32_t fontIdx, int32_t x, int32_t y,
    const wchar_t* str, bool isMono)
{
    if (!pDestBuf || !str || fontIdx < 0 || fontIdx >= 25 || !FontObjs[fontIdx]) return;
    LARGE_INTEGER fontT0 = {};
    if (g_diagTrace) QueryPerformanceCounter(&fontT0);
    str = TranslateFanPatchOptionsText(str);
    SGPVObject* vobj = FontObjs[fontIdx];
    int fontH = GetNativeFontHeight(fontIdx);
    FontColorProfile prof = AnalyzeFontPalette(vobj);
    int targetPx = prof.isDarkInkFont ? 13 : GetTargetCjkPx(fontIdx, fontH, prof);
    int32_t destx = x;
    int32_t desty = y;

    // Resolve 16BPP color for CJK / Journal glyphs
    uint16_t fg16 = 0xFFFF;
    uint16_t sh16 = 0x0001;
    bool drawShadow = true;

    if (isMono) {
        fg16 = FontForeground16;
        sh16 = (FontShadow16 != 0) ? FontShadow16 : 0x0001;
        drawShadow = (FontShadow16 != 0) && IsLightColor16(fg16);
    } else {
        uint16_t* pal16 = vobj->pShadeCurrent ? vobj->pShadeCurrent : vobj->p16BPPPalette;
        if (pal16) {
            fg16 = pal16[prof.fgIndex];
            if (fg16 == 0) {
                fg16 = prof.isDarkInkFont ? 0x0001 : 0xFFFF;
            }
            if (prof.hasShadow) {
                sh16 = pal16[prof.shadowIndex];
            }
        }
        if (prof.isDarkInkFont) {
            // High-contrast Journal parchment colors:
            //   Completed / Headers (originally dark) -> Deep espresso ink (DoneColor)
            //   Active / Unfinished (originally hard-to-read white) -> Crimson red ink (ActiveColor)
            bool isActiveQuest = IsLightColor16(fg16);
            fg16 = GameGet16BPPColor(isActiveQuest ? g_journalActiveRGB : g_journalDoneRGB);
            drawShadow = false;
        } else {
            drawShadow = IsLightColor16(fg16);
        }
    }

    // Special compact 2-line auto-wrap for tall single-line cells (e.g. Journal rows: 30px tall)
    bool autoTwoLineWrap = false;
    int32_t lineStepY = fontH;
    int32_t wrapRight = FontDestRegion.iRight - 2;
    if (!FontDestWrap && fontH >= 24 && targetPx <= 15) {
        int32_t clipH = FontDestRegion.iBottom - FontDestRegion.iTop;
        if (clipH >= 28) {
            int16_t fullW = MeasureStringN(str, 0xFFFFFFFFu, fontIdx);
            if (x + fullW > wrapRight) {
                autoTwoLineWrap = true;
                lineStepY = 14;
                desty = FontDestRegion.iTop - (prof.inkedMinY > 2 ? (prof.inkedMinY - 2) : 0);
            }
        }
    }

    EnterCriticalSection(&g_cacheCS);
    while (*str != L'\0') {
        uint16_t ch = static_cast<uint16_t>(*str++);
        if (prof.isDarkInkFont || IsCustomUnicodeChar(ch)) {
            static bool s_loggedFirst = false;
            if (!s_loggedFirst) {
                s_loggedFirst = true;
                LogMsg("First CJK render: U+%04X font=%d h=%d inkedH=%d px=%d bpp=%u pitch=%u fg16=0x%04X mono=%d",
                       ch, fontIdx, fontH, prof.inkedHeight, targetPx, gbPixelDepth, pitchBytes, fg16, isMono ? 1 : 0);
            }
            // In autoTwoLineWrap, wrap BEFORE an ASCII word if the whole word won't fit
            if (autoTwoLineWrap && !IsCustomUnicodeChar(ch) && ch != L' ' && destx > x) {
                const wchar_t* wp = str - 1;
                int wordW = 0;
                while (*wp && *wp != L' ' && !IsCustomUnicodeChar(static_cast<uint16_t>(*wp))) {
                    wordW += GetCachedGlyph(fontIdx, fontH, prof, *wp).advance;
                    ++wp;
                }
                if (destx + wordW > wrapRight && (x + wordW <= wrapRight)) {
                    destx = x;
                    desty += lineStepY;
                }
            }
            const CachedGlyph& g = GetCachedGlyph(fontIdx, fontH, prof, ch);
            if ((FontDestWrap || autoTwoLineWrap) && (destx + g.width > wrapRight)) {
                destx = x;
                desty += lineStepY;
                if (ch == L' ') continue;
            }
            if (gbPixelDepth != 8) {
                bool glyphShadow = drawShadow && (targetPx >= 10);
                BlitGlyph16(reinterpret_cast<uint16_t*>(pDestBuf), pitchBytes,
                            destx, desty, g, &FontDestRegion, fg16, sh16, glyphShadow);
            }
            destx += g.advance;
        } else {
            // In autoTwoLineWrap, wrap BEFORE an English word (e.g. "(Mt." or "Gigas") if the whole word won't fit
            if (autoTwoLineWrap && ch != L' ' && destx > x) {
                // Measure contiguous ASCII word starting at (str - 1)
                const wchar_t* wp = str - 1;
                int wordW = 0;
                while (*wp && *wp != L' ' && !IsCustomUnicodeChar(static_cast<uint16_t>(*wp))) {
                    wordW += GetNativeCharWidth(vobj, GetNativeGlyphIndex(static_cast<uint16_t>(*wp)));
                    ++wp;
                }
                if (destx + wordW > wrapRight && (x + wordW <= wrapRight)) {
                    destx = x;
                    desty += lineStepY;
                }
            }
            int16_t idx = GetNativeGlyphIndex(ch);
            int charW = GetNativeCharWidth(vobj, idx);
            if (autoTwoLineWrap && (destx + charW > wrapRight)) {
                destx = x;
                desty += lineStepY;
                if (ch == L' ') continue;
            } else if (FontDestWrap && GameBltIsClipped(vobj, destx, desty, idx, &FontDestRegion)) {
                destx = x;
                const ETRLEObject& e = vobj->pETRLEObject[idx];
                desty += static_cast<int32_t>(e.usHeight) + static_cast<int32_t>(e.sOffsetY);
            }
            if (isMono) {
                if (gbPixelDepth == 8) {
                    GameBlt8Mono(pDestBuf, pitchBytes, vobj, destx, desty, idx, &FontDestRegion,
                                 FontForeground8, FontBackground8);
                } else {
                    GameBlt16Mono(reinterpret_cast<uint16_t*>(pDestBuf), pitchBytes, vobj,
                                  destx, desty, idx, &FontDestRegion,
                                  FontForeground16, FontBackground16, FontShadow16);
                }
            } else {
                if (gbPixelDepth == 8) {
                    GameBlt8Trans(reinterpret_cast<uint16_t*>(pDestBuf), pitchBytes, vobj,
                                  destx, desty, idx, &FontDestRegion);
                } else {
                    GameBlt16Trans(reinterpret_cast<uint16_t*>(pDestBuf), pitchBytes, vobj,
                                   destx, desty, idx, &FontDestRegion);
                }
            }
            destx += charW;
        }
    }
    LeaveCriticalSection(&g_cacheCS);
    if (g_diagTrace) {
        LARGE_INTEGER fontT1 = {};
        QueryPerformanceCounter(&fontT1);
        double ms = DiagQpcToMs(fontT1.QuadPart - fontT0.QuadPart);
        InterlockedIncrement(&g_diagFontCalls);
        if (ms > g_diagFontMaxMs) g_diagFontMaxMs = ms;
        if (ms >= 10.0) {
            DiagLog("FONT_SLOW font=%d dt=%.2fms", fontIdx, ms);
        }
    }
}

static uint32_t __cdecl Hook_mprintf(int32_t x, int32_t y, wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);

    uint32_t pitch = 0;
    uint8_t* pDest = GameLockSurface(FontDestBuffer, &pitch);
    RenderStringToBuffer(pDest, pitch, FontDefault, x, y, buf, true);
    GameUnlockSurface(FontDestBuffer);
    return 0;
}

static uint32_t __cdecl Hook_gprintf(int32_t x, int32_t y, wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);

    uint32_t pitch = 0;
    uint8_t* pDest = GameLockSurface(FontDestBuffer, &pitch);
    RenderStringToBuffer(pDest, pitch, FontDefault, x, y, buf, false);
    GameUnlockSurface(FontDestBuffer);
    return 0;
}

static uint32_t __cdecl Hook_gprintfDirty(int32_t x, int32_t y, wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);

    uint32_t pitch = 0;
    uint8_t* pDest = GameLockSurface(FontDestBuffer, &pitch);
    RenderStringToBuffer(pDest, pitch, FontDefault, x, y, buf, false);
    GameUnlockSurface(FontDestBuffer);

    int16_t w = MeasureStringN(buf, 0xFFFFFFFFu, FontDefault);
    int32_t h = GetNativeFontHeight(FontDefault);
    GameInvalidate(x, y, x + w, y + h, 1);
    return 0;
}

static uint32_t __cdecl Hook_gprintf_buffer(
    uint8_t* pDestBuf, uint32_t pitchBytes, uint32_t fontType,
    int32_t x, int32_t y, wchar_t* fmt, ...)
{
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);

    RenderStringToBuffer(pDestBuf, pitchBytes, static_cast<int32_t>(fontType), x, y, buf, false);
    return 0;
}

static uint32_t __cdecl Hook_mprintf_buffer(
    uint8_t* pDestBuf, uint32_t pitchBytes, uint32_t fontType,
    int32_t x, int32_t y, wchar_t* fmt, ...)
{
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    GameVswprintf()(buf, fmt, ap);
    va_end(ap);

    RenderStringToBuffer(pDestBuf, pitchBytes, static_cast<int32_t>(fontType), x, y, buf, true);
    return 0;
}

// ---------------------------------------------------------------------------
// CJK Line-Wrapping Hooks (W8TextBuffer::UpdateLayout & ShowNotice)
// ---------------------------------------------------------------------------
static inline bool IsCjkBreakable(uint16_t ch) {
    return (ch >= 0x2E80 && ch <= 0x9FFF) ||
           (ch >= 0xF900 && ch <= 0xFAFF) ||
           (ch >= 0xFF00 && ch <= 0xFFEF);
}

static inline bool IsNoLineStartPunct(uint16_t ch) {
    switch (ch) {
        case L'，': case L'。': case L'！': case L'？': case L'、':
        case L'：': case L'；': case L'）': case L'」': case L'』':
        case L'】': case L'》': case L'〉': case L'．': case L'…':
        case L'—': case L'～':
        case L',': case L'.': case L'!': case L'?': case L':':
        case L';': case L')': case L']': case L'}':
            return true;
        default:
            return false;
    }
}

static inline bool IsNoLineEndPunct(uint16_t ch) {
    switch (ch) {
        case L'（': case L'「': case L'『': case L'【': case L'《': case L'〈':
        case L'(': case L'[': case L'{':
            return true;
        default:
            return false;
    }
}

static bool __fastcall ShouldBreakShowNotice(uint16_t prevChar, uint16_t curChar) {
    if (curChar == L' ' || curChar == L'\t' || curChar == 0 || curChar == L'\n') {
        return true;
    }
    if (IsNoLineStartPunct(curChar)) {
        return false;
    }
    if (IsNoLineEndPunct(prevChar)) {
        return false;
    }
    return IsCjkBreakable(prevChar) || IsCjkBreakable(curChar);
}

static const uintptr_t g_showNoticeBreakYes = ADDR_ShowNotice_BreakYes;
static const uintptr_t g_showNoticeBreakNo  = ADDR_ShowNotice_BreakNo;

// Mid-function detour at 0x0058AF27 inside ShowNotice:
//   edi points to curChar (already advanced +2); [edi-2] is prevChar; ax == curChar
static __declspec(naked) void Hook_ShowNotice_WordBreak() {
    __asm {
        push ecx
        push edx
        movzx edx, ax              // arg2 (edx) = curChar
        movzx ecx, word ptr [edi-2]// arg1 (ecx) = prevChar
        call ShouldBreakShowNotice
        test al, al
        pop edx
        pop ecx
        jnz do_break
        mov ax, word ptr [edi]     // restore ax = curChar
        jmp dword ptr [g_showNoticeBreakNo]
    do_break:
        jmp dword ptr [g_showNoticeBreakYes]
    }
}

struct W8TextBufferRaw {
    void*    vtable;          // +0x00
    int32_t  left;            // +0x04
    int32_t  top;             // +0x08
    int32_t  right;           // +0x0C
    int32_t  bottom;          // +0x10
    int32_t  pLeft;           // +0x14
    int32_t  pTop;            // +0x18
    int32_t  pRight;          // +0x1C
    int32_t  pBottom;         // +0x20
    int32_t  field_24;        // +0x24
    int32_t  m_font;          // +0x28
    int32_t  m_lineCount;     // +0x2C
    uint32_t m_lineHeight;    // +0x30
    wchar_t* m_buffer;        // +0x34
    uint32_t m_layoutMode;    // +0x38
    uint32_t m_maxLineWidth;  // +0x3C
};
static_assert(offsetof(W8TextBufferRaw, m_font) == 0x28, "m_font offset");
static_assert(offsetof(W8TextBufferRaw, m_lineCount) == 0x2C, "m_lineCount offset");
static_assert(offsetof(W8TextBufferRaw, m_buffer) == 0x34, "m_buffer offset");
static_assert(offsetof(W8TextBufferRaw, m_layoutMode) == 0x38, "m_layoutMode offset");
static_assert(offsetof(W8TextBufferRaw, m_maxLineWidth) == 0x3C, "m_maxLineWidth offset");

static void __fastcall Hook_W8TextBuffer_UpdateLayout(W8TextBufferRaw* self, void*) {
    if (!self || !self->m_buffer) return;
    self->m_lineCount = 1;
    if ((self->m_layoutMode & 0x40u) != 0) {
        self->m_maxLineWidth = static_cast<uint32_t>(wcslen(self->m_buffer));
        return;
    }

    int32_t availWidth = self->right - self->left;
    if (availWidth <= 0) availWidth = 1;
    int32_t font = self->m_font;

    // Translate known mod/widescreen multi-line option text BEFORE wrapping
    const wchar_t* srcPtr = TranslateFanPatchOptionsText(self->m_buffer);

    // Check if string contains any Unicode char >= 0x0100
    bool hasCjk = false;
    for (const wchar_t* p = srcPtr; *p; ++p) {
        if (IsCustomUnicodeChar(static_cast<uint16_t>(*p))) {
            hasCjk = true;
            break;
        }
    }

    // Standard English / mixed CJK token-based wrapping
    // For English-only text, preserve spaces and exact width logic;
    // for CJK/mixed text, break cleanly between CJK glyphs while keeping Latin words intact.
    std::wstring src(srcPtr);
    std::wstring out;
    out.reserve(src.size() + 32);

    uint32_t maxLineW = 0;
    int32_t  curLineW = 0;
    int32_t  lines    = 1;

    size_t i = 0;
    size_t n = src.size();
    while (i < n) {
        wchar_t ch = src[i];
        if (ch == L'\n') {
            if (static_cast<uint32_t>(curLineW) > maxLineW) maxLineW = static_cast<uint32_t>(curLineW);
            out.push_back(L'\n');
            curLineW = 0;
            ++lines;
            ++i;
            continue;
        }

        // Build one indivisible token
        size_t tokStart = i;
        if (ch == L' ') {
            ++i;
        } else if (hasCjk && IsCjkBreakable(static_cast<uint16_t>(ch))) {
            ++i;
            // Attach opening punct to following char, and trailing closing punct to current char
            while (i < n && IsNoLineEndPunct(static_cast<uint16_t>(src[i - 1])) && src[i] != L'\n') {
                ++i;
            }
            while (i < n && IsNoLineStartPunct(static_cast<uint16_t>(src[i]))) {
                ++i;
            }
        } else {
            // Latin/ASCII word (keep whole word together, e.g. "(Arnika)")
            while (i < n && src[i] != L' ' && src[i] != L'\n' &&
                   !(hasCjk && IsCjkBreakable(static_cast<uint16_t>(src[i])))) {
                ++i;
            }
            // Attach trailing CJK closing punct if any
            while (i < n && IsNoLineStartPunct(static_cast<uint16_t>(src[i]))) {
                ++i;
            }
        }

        std::wstring tok = src.substr(tokStart, i - tokStart);
        int32_t tokW = MeasureStringN(tok.c_str(), static_cast<uint32_t>(tok.size()), font);

        if (curLineW > 0 && curLineW + tokW >= availWidth) {
            if (static_cast<uint32_t>(curLineW) > maxLineW) maxLineW = static_cast<uint32_t>(curLineW);
            // Strip trailing space before newline
            if (!out.empty() && out.back() == L' ') out.pop_back();
            out.push_back(L'\n');
            curLineW = 0;
            ++lines;
            // Skip leading space on newly wrapped line
            if (tok == L" ") continue;
        }

        out += tok;
        curLineW += tokW;
    }

    if (static_cast<uint32_t>(curLineW) > maxLineW) maxLineW = static_cast<uint32_t>(curLineW);
    self->m_lineCount = lines;
    self->m_maxLineWidth = maxLineW;

    // Reallocate m_buffer using the game's own operator new/delete if length changed
    if (out.size() <= src.size()) {
        std::memcpy(self->m_buffer, out.c_str(), (out.size() + 1) * sizeof(wchar_t));
    } else {
        wchar_t* newBuf = static_cast<wchar_t*>(GameOpNew((out.size() + 1) * sizeof(wchar_t)));
        if (newBuf) {
            std::memcpy(newBuf, out.c_str(), (out.size() + 1) * sizeof(wchar_t));
            GameOpDelete(self->m_buffer);
            self->m_buffer = newBuf;
        }
    }
}

// ---------------------------------------------------------------------------
// Confirm/Warning Popup Dialog CJK Wrapping (W8ConfirmDialog::WrapText @ 0x005D2AF0)
// Original only splits on ASCII spaces via wcscspn(L" "), stretching CJK-only
// confirmation messages (e.g. Assemble Party <6 members) wider than 640px and
// pushing the modal dialog + Yes/No buttons off-screen.
// ---------------------------------------------------------------------------
static uint32_t __fastcall Hook_ConfirmDialog_WrapText(uint8_t* self, void*, const wchar_t* text) {
    if (!self) return 0;
    int32_t font = *reinterpret_cast<int32_t*>(ADDR_g_confirm_dialog_font);
    int32_t boxW = *reinterpret_cast<int32_t*>(self + 0x30);
    int32_t maxW = (boxW > 40) ? boxW : 250;
    if (maxW > 380) maxW = 380; // Keep auto-resized dialog (1.25x) comfortably inside 640px

    std::wstring src = text ? text : L"";
    bool hasCjk = false;
    for (wchar_t c : src) {
        if (IsCustomUnicodeChar(static_cast<uint16_t>(c))) {
            hasCjk = true;
            break;
        }
    }

    std::vector<std::wstring> lines;
    std::wstring curLine;
    int32_t curW = 0;

    auto flushLine = [&]() {
        while (!curLine.empty() && curLine.back() == L' ') curLine.pop_back();
        lines.push_back(std::move(curLine));
        curLine.clear();
        curW = 0;
    };

    size_t i = 0;
    size_t n = src.size();
    while (i < n) {
        wchar_t ch = src[i];
        if (ch == L'\r') { ++i; continue; }
        if (ch == L'\n') {
            flushLine();
            ++i;
            continue;
        }

        size_t tokStart = i;
        if (ch == L' ') {
            ++i;
        } else if (hasCjk && IsCjkBreakable(static_cast<uint16_t>(ch))) {
            ++i;
            while (i < n && IsNoLineEndPunct(static_cast<uint16_t>(src[i - 1])) && src[i] != L'\n') {
                ++i;
            }
            while (i < n && IsNoLineStartPunct(static_cast<uint16_t>(src[i]))) {
                ++i;
            }
        } else {
            while (i < n && src[i] != L' ' && src[i] != L'\n' && src[i] != L'\r' &&
                   !(hasCjk && IsCjkBreakable(static_cast<uint16_t>(src[i])))) {
                ++i;
            }
            while (i < n && IsNoLineStartPunct(static_cast<uint16_t>(src[i]))) {
                ++i;
            }
        }

        std::wstring tok = src.substr(tokStart, i - tokStart);
        int32_t tokW = MeasureStringN(tok.c_str(), static_cast<uint32_t>(tok.size()), font);

        if (curW > 0 && curW + tokW > maxW) {
            flushLine();
            if (tok == L" ") continue;
        }

        if (curLine.empty() && tok == L" ") continue;
        curLine += tok;
        curW += tokW;
    }

    if (!curLine.empty() || lines.empty()) {
        flushLine();
    }

    Malloc_t gm = GameMalloc();
    uint32_t count = static_cast<uint32_t>(lines.size());
    wchar_t** arr = static_cast<wchar_t**>(gm(count * sizeof(wchar_t*)));
    if (!arr) {
        *reinterpret_cast<wchar_t***>(self + 0x8C) = nullptr;
        return 0;
    }
    for (uint32_t k = 0; k < count; ++k) {
        size_t bytes = (lines[k].size() + 1) * sizeof(wchar_t);
        wchar_t* buf = static_cast<wchar_t*>(gm(bytes));
        if (buf) {
            std::memcpy(buf, lines[k].c_str(), bytes);
        }
        arr[k] = buf;
    }
    *reinterpret_cast<wchar_t***>(self + 0x8C) = arr;
    return count;
}

// ---------------------------------------------------------------------------
// PortraitQuote Top Dialogue Bubble CJK Wrapping (MeasureWrappedText / DrawWrappedText)
// ---------------------------------------------------------------------------
static inline bool IsQuoteControlChar(uint16_t ch) {
    return ch >= 0x00B2 && ch <= 0x00B5;
}

static int32_t ProcessPortraitWrappedText(
    int32_t x, int32_t y, uint32_t wrapWidth, int32_t lineSpacing, int32_t font,
    uint8_t colour, const wchar_t* text, int32_t background, int32_t dirty, int32_t flags,
    uint32_t* outEdge, bool doDraw)
{
    if (!text) return 0;

    const uint32_t wrapW     = wrapWidth & 0xFFFFu;
    const int32_t  spacing   = lineSpacing & 0xFF;
    int32_t  activeFont      = font;
    uint8_t  activeColour    = colour;
    int32_t  drawX           = x;
    int32_t  drawY           = y;
    int32_t  remainingWidth  = static_cast<int32_t>(wrapWidth);
    uint32_t lineWidth       = 0;
    int32_t  lineCount       = 1;
    uint16_t section         = 1;   // 1 = WRAPPED_TEXT_LEFT, 2 = WRAPPED_TEXT_CENTER (0xB3)
    bool     alternate       = false;
    bool     justAutoWrapped = false;

    std::wstring line;
    line.reserve(128);

    auto emitLine = [&](bool trimTrailingSpace) {
        if (!doDraw) return;
        std::wstring renderBuf = line;
        if (trimTrailingSpace) {
            while (!renderBuf.empty() && renderBuf.back() == L' ') {
                renderBuf.pop_back();
            }
        }
        if (flags & 0x20) GameSetFontShadow(0);
        GameDrawWrappedTextLine(
            renderBuf.empty() ? const_cast<wchar_t*>(L"") : &renderBuf[0],
            drawX, drawY, remainingWidth, activeFont,
            activeColour, static_cast<uint8_t>(background),
            static_cast<uint8_t>(dirty != 0 ? 1 : 0),
            static_cast<uint32_t>(section));
        if (flags & 0x20) GameSetFontShadow(2);
    };

    auto startNewLine = [&]() {
        drawY += static_cast<int32_t>(GameGetFontHeight(activeFont)) + spacing;
        ++lineCount;
        line.clear();
        lineWidth = 0;
        remainingWidth = static_cast<int32_t>(wrapWidth);
        drawX = x;
    };

    // Check if string contains any custom Unicode character >= 0x0100
    bool hasCjk = false;
    for (const wchar_t* p = text; *p; ++p) {
        if (IsCustomUnicodeChar(static_cast<uint16_t>(*p))) {
            hasCjk = true;
            break;
        }
    }

    const size_t n = wcslen(text);
    size_t i = 0;

    while (i < n) {
        wchar_t ch = text[i];

        // Explicit newline
        if (ch == L'\n') {
            emitLine(true);
            if (lineCount == 1 && outEdge != nullptr) {
                *outEdge = 0xFFFFFFFFu;
            }
            startNewLine();
            justAutoWrapped = false;
            ++i;
            continue;
        }

        // Inline control codes 0xB2..0xB5 (font toggle / centered section / color)
        if (IsQuoteControlChar(static_cast<uint16_t>(ch))) {
            size_t tokStart = i;
            while (i < n && text[i] != L' ' && text[i] != L'\n') {
                ++i;
            }
            size_t tokLen = i - tokStart;
            if (i < n && text[i] == L' ') {
                ++i; // consume delimiter space just like original parser
            }
            wchar_t code = text[tokStart];

            if (code == 0x00B2) {
                emitLine(false);
                int32_t span = MeasureStringN(line.c_str(), static_cast<uint32_t>(line.size()), activeFont);
                remainingWidth -= static_cast<int32_t>(lineWidth);
                drawX += span;
                line.clear();
                if (alternate) {
                    alternate = false;
                    activeFont = font;
                } else {
                    activeFont = GameFont12Point1;
                    GameSetFontShadow(0);
                    alternate = true;
                }
            } else if (code == 0x00B3) {
                if (section == 2) {
                    emitLine(true);
                    section = 1;
                    if (lineCount == 1 && outEdge != nullptr) {
                        *outEdge = 0xFFFFFFFFu;
                    }
                    startNewLine();
                } else {
                    section = 2;
                    line.clear();
                    lineWidth = 0;
                }
            } else if (code == 0x00B4 || code == 0x00B5) {
                emitLine(false);
                if (code == 0x00B4 && tokLen >= 2 && text[tokStart + 1] != L' ' && text[tokStart + 1] < 0x100) {
                    activeColour = static_cast<uint8_t>(text[tokStart + 1]);
                }
                int32_t span = MeasureStringN(line.c_str(), static_cast<uint32_t>(line.size()), activeFont);
                remainingWidth -= static_cast<int32_t>(lineWidth);
                drawX += span;
                line.clear();
                if (code == 0x00B5) {
                    activeColour = colour;
                }
            }
            justAutoWrapped = false;
            continue;
        }

        // Space token
        if (ch == L' ') {
            ++i;
            if (line.empty() && justAutoWrapped) {
                continue; // skip leading space on an auto-wrapped line
            }
            // Peek ahead: ignore trailing spaces immediately before '\n' or end-of-string
            size_t peek = i;
            while (peek < n && text[peek] == L' ') ++peek;
            if (peek >= n || text[peek] == L'\n') {
                continue;
            }
            uint32_t spW = static_cast<uint32_t>(MeasureStringN(L" ", 1, activeFont));
            if (lineWidth > 0 && lineWidth + spW > wrapW) {
                emitLine(true);
                if (lineCount == 1 && outEdge != nullptr) {
                    *outEdge = 0xFFFFFFFFu;
                }
                startNewLine();
                justAutoWrapped = true;
            } else {
                line.push_back(L' ');
                lineWidth += spW;
                justAutoWrapped = false;
            }
            continue;
        }

        // Build one indivisible text token (CJK char + attached kinsoku punct, or whole Latin word)
        size_t tokStart = i;
        if (hasCjk && IsCjkBreakable(static_cast<uint16_t>(ch))) {
            ++i;
            while (i < n && IsNoLineEndPunct(static_cast<uint16_t>(text[i - 1])) &&
                   text[i] != L'\n' && !IsQuoteControlChar(static_cast<uint16_t>(text[i]))) {
                if (IsCjkBreakable(static_cast<uint16_t>(text[i]))) {
                    ++i;
                } else if (text[i] != L' ') {
                    // Glue opening CJK bracket/quote to following Latin word, e.g. 「Arnika」
                    while (i < n && text[i] != L' ' && text[i] != L'\n' &&
                           !IsQuoteControlChar(static_cast<uint16_t>(text[i])) &&
                           !IsCjkBreakable(static_cast<uint16_t>(text[i]))) {
                        ++i;
                    }
                } else {
                    break;
                }
            }
            while (i < n && IsNoLineStartPunct(static_cast<uint16_t>(text[i]))) {
                ++i;
            }
        } else {
            // Latin/ASCII word (keep whole word together, e.g. "(Arnika)")
            while (i < n && text[i] != L' ' && text[i] != L'\n' &&
                   !IsQuoteControlChar(static_cast<uint16_t>(text[i])) &&
                   !(hasCjk && IsCjkBreakable(static_cast<uint16_t>(text[i])))) {
                ++i;
            }
            // Glue opening ASCII bracket directly before CJK if any, e.g. "(中文)"
            while (i < n && IsNoLineEndPunct(static_cast<uint16_t>(text[i - 1])) &&
                   text[i] != L'\n' && !IsQuoteControlChar(static_cast<uint16_t>(text[i]))) {
                ++i;
            }
            // Attach trailing closing punctuation (e.g. "(Arnika)，" or "(Mook)。")
            while (i < n && IsNoLineStartPunct(static_cast<uint16_t>(text[i]))) {
                ++i;
            }
        }

        size_t tokLen = i - tokStart;
        uint32_t tokW = static_cast<uint32_t>(
            MeasureStringN(text + tokStart, static_cast<uint32_t>(tokLen), activeFont));

        if (lineWidth > 0 && lineWidth + tokW > wrapW) {
            emitLine(true);
            if (lineCount == 1 && outEdge != nullptr) {
                *outEdge = lineWidth + tokW;
            }
            startNewLine();
            justAutoWrapped = true;
        }

        line.append(text + tokStart, tokLen);
        lineWidth += tokW;
        justAutoWrapped = false;
    }

    // Flush final line
    emitLine(true);

    return (static_cast<int32_t>(GameGetFontHeight(font)) + spacing) * lineCount;
}

static int32_t __cdecl Hook_MeasureWrappedText(
    int32_t x, int32_t y, uint32_t wrapWidth, int32_t lineSpacing, int32_t font,
    int32_t /*altFontUnused*/, const wchar_t* text, int32_t /*p8*/, int32_t /*p9*/, int32_t /*p10*/,
    uint32_t* outEdge)
{
    text = TranslateFanPatchOptionsText(text);
    return ProcessPortraitWrappedText(
        x, y, wrapWidth, lineSpacing, font, 0, text, 0, 0, 0, outEdge, false);
}

static int32_t __cdecl Hook_DrawWrappedText(
    int32_t x, int32_t y, uint32_t wrapWidth, int32_t lineSpacing, int32_t font,
    uint8_t colour, const wchar_t* text, int32_t background, int32_t dirty, int32_t flags)
{
    text = TranslateFanPatchOptionsText(text);
    return ProcessPortraitWrappedText(
        x, y, wrapWidth, lineSpacing, font, colour, text, background, dirty, flags, nullptr, true);
}

// ---------------------------------------------------------------------------
// NPC Dialogue Keyword List Display Localization + Multi-Line Wrapping
// (Underlying entries, saves, sorting, and bottom input box stay pure English)
// ---------------------------------------------------------------------------
static CRITICAL_SECTION g_kwCS;
static std::unordered_map<std::wstring, std::wstring> g_keywordDisplayMap; // lower EN -> ZH
static std::unordered_map<const void*, std::wstring>  g_keywordOrigMap;    // W8DialogTextEntry* -> raw EN

static std::wstring TrimWide(const std::wstring& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == L' ' || s[b] == L'\t' || s[b] == L'\r' || s[b] == L'\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == L' ' || s[e - 1] == L'\t' || s[e - 1] == L'\r' || s[e - 1] == L'\n')) --e;
    return s.substr(b, e - b);
}

// Mirror StripNpcKeywordPunctuation (NPC Scripting.cpp:332) so "Sgt. Balbrak" / "Sgt Balbrak"
// and "Mt. Gigas" / "Mt Gigas" always normalize to the exact same lookup key.
static std::wstring NormalizeKeywordKey(const std::wstring& s) {
    std::wstring trimmed = TrimWide(s);
    std::wstring out;
    out.reserve(trimmed.size());
    bool prevSpace = false;
    for (wchar_t c : trimmed) {
        if (c == L'!' || c == L'?' || c == L'@' || c == L'#' ||
            c == L'$' || c == L',' || c == L'.' || c == L'"' || c == L':') {
            continue;
        }
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
        if (c == L' ') {
            if (prevSpace || out.empty()) continue;
            prevSpace = true;
        } else {
            prevSpace = false;
        }
        out.push_back(c);
    }
    while (!out.empty() && out.back() == L' ') out.pop_back();
    return out;
}

static void LoadKeywordDisplayMap(HMODULE hMod) {
    std::vector<std::string> candidates;
    candidates.push_back("Data\\STRINGS\\keywords_zh_tw.txt");
    char modPath[MAX_PATH] = {};
    if (GetModuleFileNameA(hMod, modPath, MAX_PATH) > 0) {
        std::string dir(modPath);
        size_t sl = dir.find_last_of("\\/");
        if (sl != std::string::npos) {
            candidates.push_back(dir.substr(0, sl + 1) + "Data\\STRINGS\\keywords_zh_tw.txt");
        }
    }

    FILE* fp = nullptr;
    std::string openedPath;
    for (const auto& p : candidates) {
        if (fopen_s(&fp, p.c_str(), "rb") == 0 && fp) {
            openedPath = p;
            break;
        }
    }
    if (!fp) {
        LogMsg("INFO: keywords_zh_tw.txt not found; keyword list display localization disabled.");
        return;
    }

    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    std::string raw;
    if (sz > 0) {
        raw.resize(static_cast<size_t>(sz));
        size_t rd = fread(&raw[0], 1, raw.size(), fp);
        raw.resize(rd);
    }
    fclose(fp);

    size_t pos = 0;
    if (raw.size() >= 3 &&
        static_cast<uint8_t>(raw[0]) == 0xEF &&
        static_cast<uint8_t>(raw[1]) == 0xBB &&
        static_cast<uint8_t>(raw[2]) == 0xBF) {
        pos = 3;
    }

    size_t loaded = 0;
    while (pos < raw.size()) {
        size_t eol = raw.find('\n', pos);
        if (eol == std::string::npos) eol = raw.size();
        std::string line = raw.substr(pos, eol - pos);
        pos = (eol < raw.size()) ? (eol + 1) : raw.size();

        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        std::string enUtf8 = line.substr(0, tab);
        std::string zhUtf8 = line.substr(tab + 1);
        if (enUtf8.empty() || zhUtf8.empty()) continue;

        int enLen = MultiByteToWideChar(CP_UTF8, 0, enUtf8.c_str(), static_cast<int>(enUtf8.size()), nullptr, 0);
        int zhLen = MultiByteToWideChar(CP_UTF8, 0, zhUtf8.c_str(), static_cast<int>(zhUtf8.size()), nullptr, 0);
        if (enLen <= 0 || zhLen <= 0) continue;

        std::wstring enW(static_cast<size_t>(enLen), 0);
        std::wstring zhW(static_cast<size_t>(zhLen), 0);
        MultiByteToWideChar(CP_UTF8, 0, enUtf8.c_str(), static_cast<int>(enUtf8.size()), &enW[0], enLen);
        MultiByteToWideChar(CP_UTF8, 0, zhUtf8.c_str(), static_cast<int>(zhUtf8.size()), &zhW[0], zhLen);

        std::wstring key = NormalizeKeywordKey(enW);
        std::wstring val = TrimWide(zhW);
        if (!key.empty() && !val.empty()) {
            g_keywordDisplayMap[key] = val;
            ++loaded;
        }
    }

    LogMsg("Loaded %zu keyword display entries from %s", loaded, openedPath.c_str());
}

static void* __fastcall Hook_CreateDialogTextEntry(
    void* self, void*,
    const wchar_t* prefix, const wchar_t* text,
    uint32_t prefixPal, uint32_t textPal,
    const SGPRect* bounds, int32_t font,
    uint8_t category, uint32_t layoutMode, uint8_t shorten)
{
    // Only intercept NPC dialogue keyword list entries (prefix == nullptr && shorten != 0)
    if (prefix == nullptr && text != nullptr && shorten != 0) {
        std::wstring orig(text);
        std::wstring trimmed = TrimWide(orig);
        std::wstring key = NormalizeKeywordKey(trimmed);

        std::wstring display = orig;
        auto it = g_keywordDisplayMap.find(key);
        if (it != g_keywordDisplayMap.end()) {
            if (key == L"[no keywords]") {
                display = L" " + it->second;
            } else {
                const std::wstring& zh = it->second;
                int32_t availW = (bounds && bounds->iRight > bounds->iLeft)
                    ? (bounds->iRight - bounds->iLeft)
                    : 120;
                std::wstring singleLine = zh + L" " + trimmed;
                int32_t singleW = MeasureStringN(singleLine.c_str(), static_cast<uint32_t>(singleLine.size()), font);
                if (singleW < availW) {
                    display = singleLine;
                } else {
                    // Wrap cleanly with Chinese on line 1 and English on line 2
                    display = zh + L"\n" + trimmed;
                }
            }
        }

        // Enable multi-line wrapping (clear NoWrap bit 0x40) and disable single-line truncation
        uint32_t wrapLayoutMode = layoutMode & ~0x40u;
        void* res = GameDialogTextEntryCtor(
            self, prefix, display.c_str(), prefixPal, textPal,
            bounds, font, category, wrapLayoutMode, 0);

        EnterCriticalSection(&g_kwCS);
        g_keywordOrigMap[self] = orig;
        LeaveCriticalSection(&g_kwCS);
        return res;
    }

    return GameDialogTextEntryCtor(
        self, prefix, text, prefixPal, textPal, bounds, font, category, layoutMode, shorten);
}

static void __fastcall Hook_NpcKeywordArea_Configure(
    void* self, void*, const SGPRect* bounds, int32_t font, uint32_t flags)
{
    if (bounds && (bounds->iRight - bounds->iLeft) == 0x76) {
        // Vanilla uses 118px (x=482..600); 120px (x=482..602) stops cleanly right before
        // the right scrollbar/frame so no glyph touches the border.
        SGPRect widened = *bounds;
        widened.iRight = widened.iLeft + 120;
        GameAreaConfigure(self, &widened, font, flags);
        return;
    }
    GameAreaConfigure(self, bounds, font, flags);
}

static void __fastcall Hook_W8DialogTextEntry_Dtor(void* self, void*) {
    if (self) {
        EnterCriticalSection(&g_kwCS);
        g_keywordOrigMap.erase(self);
        LeaveCriticalSection(&g_kwCS);
        *reinterpret_cast<uint32_t*>(self) = ADDR_W8DialogTextEntry_Vtable;
        GameW8TextBufferDtor(self);
    }
}

static void __fastcall Hook_W8TextBuffer_CopyTextTo(W8TextBufferRaw* self, void*, wchar_t* dst) {
    if (!dst) return;
    if (self) {
        EnterCriticalSection(&g_kwCS);
        auto it = g_keywordOrigMap.find(self);
        if (it != g_keywordOrigMap.end()) {
            wcscpy(dst, it->second.c_str());
            LeaveCriticalSection(&g_kwCS);
            return;
        }
        LeaveCriticalSection(&g_kwCS);
        if (self->m_buffer) {
            wcscpy(dst, self->m_buffer);
            return;
        }
    }
    dst[0] = L'\0';
}

struct W8DialogTextAreaRaw {
    SGPRect           m_bounds;                // +0x00
    int32_t           m_font;                  // +0x10
    int32_t           m_first_visible_entry;   // +0x14
    int32_t           m_first_visible_line;    // +0x18
    void*             all_vtable;              // +0x1C
    int32_t           all_count;               // +0x20
    int32_t           all_cap;                 // +0x24
    W8TextBufferRaw** all_data;                // +0x28
    void*             vis_vtable;              // +0x2C
    int32_t           vis_count;               // +0x30
    int32_t           vis_cap;                 // +0x34
    W8TextBufferRaw** vis_data;                // +0x38
    uint8_t           m_layout_initialized;    // +0x3C
    uint8_t           m_dirty;                 // +0x3D
    uint8_t           m_selection_dirty;       // +0x3E
    uint8_t           _pad3F;                  // +0x3F
    int32_t           m_entry_spacing;         // +0x40
    uint32_t          m_behavior_flags;        // +0x44
    int32_t           m_line_height_override;  // +0x48
    int32_t           m_selected_visible_entry;// +0x4C
    int32_t           m_highlighted_entry;     // +0x50
    uint8_t           m_relayout_needed;       // +0x54
    int8_t            m_category_filter;       // +0x55
    uint8_t           m_sorted;                // +0x56
};
static_assert(offsetof(W8DialogTextAreaRaw, m_first_visible_entry) == 0x14, "first_vis_entry");
static_assert(offsetof(W8DialogTextAreaRaw, vis_count) == 0x30, "vis_count");
static_assert(offsetof(W8DialogTextAreaRaw, vis_data) == 0x38, "vis_data");
static_assert(offsetof(W8DialogTextAreaRaw, m_behavior_flags) == 0x44, "behavior_flags");
static_assert(offsetof(W8DialogTextAreaRaw, m_selected_visible_entry) == 0x4C, "selected_vis_entry");
static_assert(offsetof(W8DialogTextAreaRaw, m_relayout_needed) == 0x54, "relayout_needed");

static int32_t GetDialogTextAreaLineHeight(const W8DialogTextAreaRaw* area) {
    if (!area || !area->m_layout_initialized) return -1;
    if (area->m_line_height_override != -1) return area->m_line_height_override;
    return static_cast<int32_t>(GameGetFontHeight(area->m_font));
}

static uint32_t FindVisibleEntryAtLineFixed(const W8DialogTextAreaRaw* area, int32_t target, uint32_t spacing) {
    if (!area || target < 0 || !area->vis_data || area->vis_count <= 0) return 0xFFFFFFFFu;
    uint32_t pos = 0;
    for (int32_t idx = area->m_first_visible_entry; idx < area->vis_count; ++idx) {
        W8TextBufferRaw* entry = area->vis_data[idx];
        uint32_t lines = (entry && entry->m_lineCount > 0) ? static_cast<uint32_t>(entry->m_lineCount) : 1u;
        uint32_t startLine = (idx == area->m_first_visible_entry && area->m_first_visible_line > 0)
            ? static_cast<uint32_t>(area->m_first_visible_line)
            : 0u;
        for (uint32_t ln = startLine; ln < lines + spacing; ++ln, ++pos) {
            if (pos == static_cast<uint32_t>(target)) {
                return static_cast<uint32_t>(idx);
            }
        }
    }
    return 0xFFFFFFFFu;
}

static uint32_t __fastcall Hook_DialogTextArea_HitTestEntry(W8DialogTextAreaRaw* self, void*, int32_t /*x*/, int32_t y) {
    if (!self) return 0xFFFFFFFFu;
    int32_t lh = GetDialogTextAreaLineHeight(self);
    if (lh <= 0) return 0xFFFFFFFFu;
    if (y < self->m_bounds.iTop || y >= self->m_bounds.iBottom) return 0xFFFFFFFFu;
    uint32_t fh = GameGetFontHeight(self->m_font);
    uint32_t spacing = (fh > 0) ? (static_cast<uint32_t>(self->m_entry_spacing) / fh) : 0u;
    int32_t target = (y - self->m_bounds.iTop) / lh;
    return FindVisibleEntryAtLineFixed(self, target, spacing);
}

static uint8_t __fastcall Hook_DialogTextArea_UpdateSelectionFromPoint(
    W8DialogTextAreaRaw* self, void*, int32_t x, int32_t y)
{
    if (!self || (self->m_behavior_flags & 2u) == 0) return 0;
    uint32_t found = Hook_DialogTextArea_HitTestEntry(self, nullptr, x, y);
    if (static_cast<int32_t>(found) == self->m_selected_visible_entry) {
        return 0;
    }
    uint8_t changed = GameAreaClearSelection(self);
    if (found != 0xFFFFFFFFu) {
        return GameAreaSelectEntry(self, static_cast<int32_t>(found));
    }
    return changed;
}

static uint8_t __fastcall Hook_DialogTextArea_ScrollDown(W8DialogTextAreaRaw* self, void*, uint8_t checkOnly) {
    if (!self || !self->vis_data || self->vis_count <= 0) return 0;
    int32_t lh = GetDialogTextAreaLineHeight(self);
    if (lh <= 0) return 0;
    uint32_t fh = GameGetFontHeight(self->m_font);
    uint32_t spacing = (fh > 0) ? (static_cast<uint32_t>(self->m_entry_spacing) / fh) : 0u;
    int32_t availH = self->m_bounds.iBottom - self->m_bounds.iTop;

    int32_t visibleLine = 1;
    bool hasOverflow = false;
    for (int32_t idx = self->m_first_visible_entry; idx < self->vis_count && !hasOverflow; ++idx) {
        W8TextBufferRaw* entry = self->vis_data[idx];
        uint32_t lines = (entry && entry->m_lineCount > 0) ? static_cast<uint32_t>(entry->m_lineCount) : 1u;
        uint32_t startLine = (idx == self->m_first_visible_entry && self->m_first_visible_line > 0)
            ? static_cast<uint32_t>(self->m_first_visible_line)
            : 0u;
        for (uint32_t ln = startLine; ln < lines + spacing; ++ln, ++visibleLine) {
            if (lh * visibleLine > availH) {
                hasOverflow = true;
                break;
            }
        }
    }
    if (!hasOverflow) return 0;

    if (self->m_behavior_flags & 2u) {
        // Keyword list (PointSelection): scroll by whole entry so 2-line keywords never split in half
        if (self->m_first_visible_entry >= self->vis_count - 1) return 0;
        if (!checkOnly) {
            ++self->m_first_visible_entry;
            self->m_first_visible_line = 0;
            self->m_dirty = 1;
            self->m_relayout_needed = 1;
        }
        return 1;
    }

    // Standard non-selectable text area: preserve vanilla per-line scrolling
    W8TextBufferRaw* first = self->vis_data[self->m_first_visible_entry];
    uint32_t firstLines = (first && first->m_lineCount > 0) ? static_cast<uint32_t>(first->m_lineCount) : 1u;
    if (static_cast<uint32_t>(self->m_first_visible_line) < firstLines - 1 + spacing) {
        if (!checkOnly) {
            ++self->m_first_visible_line;
            self->m_dirty = 1;
            self->m_relayout_needed = 1;
        }
        return 1;
    }
    if (self->m_first_visible_entry >= self->vis_count - 1) return 0;
    if (!checkOnly) {
        ++self->m_first_visible_entry;
        self->m_first_visible_line = 0;
        self->m_dirty = 1;
        self->m_relayout_needed = 1;
    }
    return 1;
}

// ---------------------------------------------------------------------------
// NSF NPC Script UTF-8 Round-Trip Hooks (ReadNpcScriptQuote + IAT swprintf)
// ---------------------------------------------------------------------------
static const uintptr_t g_readNpcSubquoteOk   = ADDR_ReadNpcSubquote_Ok;
static const uintptr_t g_readNpcSubquoteFail = ADDR_ReadNpcSubquote_Fail;

static uint8_t __cdecl ReadUtf8NpcSubquote(int32_t handle, char** subquotes, int32_t index, uint32_t wlenRaw) {
    uint32_t wlen = wlenRaw & 0xFFFFu;
    if (!subquotes || wlen == 0) return 1;

    std::vector<wchar_t> wide(wlen + 1, 0);
    uint32_t transferred = 0;
    GameFileRead(handle, wide.data(), wlen * 2, &transferred);
    wide[wlen] = 0;

    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wlen), nullptr, 0, nullptr, nullptr);
    if (utf8Len < 0) utf8Len = 0;

    char* dst = static_cast<char*>(GameMalloc()(static_cast<size_t>(utf8Len) + 1));
    if (!dst) return 0;

    if (utf8Len > 0) {
        WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wlen), dst, utf8Len, nullptr, nullptr);
    }
    dst[utf8Len] = '\0';
    subquotes[index] = dst;
    return 1;
}

static __declspec(naked) void Hook_ReadNpcSubquote() {
    __asm {
        push eax                 // arg4: wlenRaw (ax)
        push esi                 // arg3: index
        mov  edx, dword ptr [ebx+1]
        push edx                 // arg2: record->subquotes
        push edi                 // arg1: handle
        call ReadUtf8NpcSubquote
        add  esp, 16
        test al, al
        jz   fail_exit
        jmp  dword ptr [g_readNpcSubquoteOk]
    fail_exit:
        jmp  dword ptr [g_readNpcSubquoteFail]
    }
}

static int __cdecl Hook_Swprintf(wchar_t* dst, const wchar_t* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);

    if (dst && fmt) {
        bool isQuotedS = (fmt[0] == L' ' && fmt[1] == L'"' && fmt[2] == L'%' && fmt[3] == L'S' && fmt[4] == L'"' && fmt[5] == L'\0');
        bool isPlainS  = (!isQuotedS && fmt[0] == L'%' && fmt[1] == L'S' && fmt[2] == L'\0');
        if (isPlainS || isQuotedS) {
            const char* src = va_arg(ap, const char*);
            if (src) {
                bool hasHigh = false;
                for (const unsigned char* p = reinterpret_cast<const unsigned char*>(src); *p; ++p) {
                    if (*p >= 0x80) { hasHigh = true; break; }
                }
                if (hasHigh) {
                    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, -1, nullptr, 0);
                    if (wlen > 0) {
                        va_end(ap);
                        int outChars = wlen - 1;
                        if (isQuotedS) {
                            dst[0] = L' ';
                            dst[1] = L'"';
                            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, -1, dst + 2, wlen);
                            dst[2 + outChars] = L'"';
                            dst[3 + outChars] = L'\0';
                            return outChars + 3;
                        } else {
                            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, -1, dst, wlen);
                            return outChars;
                        }
                    }
                }
            }
            // Re-init ap if falling through
            va_end(ap);
            va_start(ap, fmt);
        }
    }

    int ret = GameVswprintf()(dst, fmt, ap);
    va_end(ap);
    return ret;
}

// ---------------------------------------------------------------------------
// Engine QoL Fixes for Fan-Patch 1.28 on Modern High-Res Windows
// 1. SuppressExitErrorBeep: Wiz8.dll+0x2316D borrows gzErrorMsg (0x006509AC)
//    as a temporary sprintf("%d") buffer when saving Launcher checkboxes to
//    wiz8.ini and never clears it, leaving "0" in gzErrorMsg. On normal exit,
//    SGPExit sees strlen(gzErrorMsg) > 0 and calls MessageBoxA(..., "0",
//    "Error", MB_ICONERROR), which vanishes on WM_QUIT after playing the
//    Windows error sound.
// 2. ScaleMouseCursor: In high-res Windowed Method=3 (e.g. 1789x1296) and
//    high-res OpenGLa Fullscreen (e.g. 1600x1200), SyncSystemCursor and
//    MouseHandler map OS pixels 1:1 into 640x480 without scaling, leaving ~87%
//    of the window as a dead zone where the OS cursor is hidden and the 3D
//    cursor is clamped off-screen at (640, 480) until dragged to top-left.
// ---------------------------------------------------------------------------
static void __cdecl ClearLauncherJunkErrorMsg() {
    char* msg = reinterpret_cast<char*>(ADDR_gzErrorMsg);
    if (!msg[0]) return;
    size_t len = 0;
    bool allDigits = true;
    while (len < 16 && msg[len] != '\0') {
        char c = msg[len];
        if (!((c >= '0' && c <= '9') || (len == 0 && c == '-'))) {
            allDigits = false;
            break;
        }
        ++len;
    }
    if (allDigits && len > 0 && len <= 6 && msg[len] == '\0') {
        LogMsg("Cleared Fan-Patch launcher leftover gzErrorMsg=\"%s\" (prevents spurious exit Error beep)", msg);
        msg[0] = '\0';
    }
}

static const uintptr_t g_sgpExitResume = ADDR_SGPExit_CheckErrorMsg_Resume;
static __declspec(naked) void Hook_SGPExit_CheckErrorMsg() {
    __asm {
        pushad
        call ClearLauncherJunkErrorMsg
        popad
        mov edi, ADDR_gzErrorMsg
        jmp dword ptr [g_sgpExitResume]
    }
}

using GetCursorPos_t = BOOL (WINAPI*)(LPPOINT);
using SetCursorPos_t = BOOL (WINAPI*)(int, int);
using MouseHandler_t = LRESULT (CALLBACK*)(int, WPARAM, LPARAM);
using QueueEvent_t   = void (__cdecl*)(uint16_t, uint32_t, uint32_t);

static GetCursorPos_t g_origGameGetCursorPos = nullptr;
static SetCursorPos_t g_origGameSetCursorPos = nullptr;
static MouseHandler_t g_origMouseHandler     = nullptr;
static uint8_t*       g_mouseTrampoline      = nullptr;
static auto           GameQueueEvent         = reinterpret_cast<QueueEvent_t>(ADDR_QueueEvent);

static bool GetWindowClientScreenRect(HWND hwnd, RECT* outRect) {
    if (!hwnd || !outRect || !IsWindow(hwnd)) return false;
    RECT r = {};
    if (!GetClientRect(hwnd, &r)) return false;
    if (r.right <= r.left || r.bottom <= r.top) return false;
    POINT tl = { r.left, r.top };
    POINT br = { r.right, r.bottom };
    if (!ClientToScreen(hwnd, &tl) || !ClientToScreen(hwnd, &br)) return false;
    outRect->left   = tl.x;
    outRect->top    = tl.y;
    outRect->right  = br.x;
    outRect->bottom = br.y;
    return (outRect->right > outRect->left) && (outRect->bottom > outRect->top);
}

static inline int ScaleCoordToGame(int rel, int span, int gameSpan) {
    if (span <= 0) return 0;
    int v = (rel * gameSpan) / span;
    if (v < 0) v = 0;
    if (v >= gameSpan) v = gameSpan - 1;
    return v;
}

static BOOL WINAPI Hook_GameGetCursorPos(LPPOINT pt) {
    if (!g_origGameGetCursorPos || !g_origGameGetCursorPos(pt) || !pt) return FALSE;
    // Fullscreen natively clamps OS cursor to 640x480; only scale in high-res windowed mode
    if (*reinterpret_cast<uint8_t*>(ADDR_g_fullscreen) != 0) return TRUE;
    HWND hwnd = *reinterpret_cast<HWND*>(ADDR_ghWindow);
    RECT cr = {};
    if (hwnd && GetWindowClientScreenRect(hwnd, &cr)) {
        int W = cr.right - cr.left;
        int H = cr.bottom - cr.top;
        if ((W > 640 || H > 480) &&
            pt->x >= cr.left && pt->x < cr.right &&
            pt->y >= cr.top  && pt->y < cr.bottom) {
            pt->x = cr.left + ScaleCoordToGame(pt->x - cr.left, W, 640);
            pt->y = cr.top  + ScaleCoordToGame(pt->y - cr.top,  H, 480);
        }
    }
    return TRUE;
}

static BOOL WINAPI Hook_GameSetCursorPos(int x, int y) {
    if (!g_origGameSetCursorPos) return FALSE;
    if (*reinterpret_cast<uint8_t*>(ADDR_g_fullscreen) != 0) {
        return g_origGameSetCursorPos(x, y);
    }
    HWND hwnd = *reinterpret_cast<HWND*>(ADDR_ghWindow);
    RECT cr = {};
    if (hwnd && GetWindowClientScreenRect(hwnd, &cr)) {
        int W = cr.right - cr.left;
        int H = cr.bottom - cr.top;
        if (W > 640 || H > 480) {
            int gx = x - cr.left;
            int gy = y - cr.top;
            if (gx < 0) gx = 0; else if (gx > 639) gx = 639;
            if (gy < 0) gy = 0; else if (gy > 479) gy = 479;
            // If the real OS cursor already maps to (gx, gy), avoid fighting/quantizing movement
            POINT cur = {};
            if (g_origGameGetCursorPos && g_origGameGetCursorPos(&cur)) {
                if (cur.x >= cr.left && cur.x < cr.right &&
                    cur.y >= cr.top  && cur.y < cr.bottom) {
                    int curGx = ScaleCoordToGame(cur.x - cr.left, W, 640);
                    int curGy = ScaleCoordToGame(cur.y - cr.top,  H, 480);
                    if (curGx == gx && curGy == gy) {
                        return TRUE;
                    }
                }
            }
            // Ceiling division guarantees ScaleCoordToGame(rel, W, 640) == gx for all W >= 640
            int rx = (gx * W + 639) / 640;
            int ry = (gy * H + 479) / 480;
            if (rx >= W) rx = W - 1;
            if (ry >= H) ry = H - 1;
            return g_origGameSetCursorPos(cr.left + rx, cr.top + ry);
        }
    }
    return g_origGameSetCursorPos(x, y);
}

static LRESULT CALLBACK Hook_MouseHandler(int code, WPARAM wParam, LPARAM lParam) {
    if (code >= 0 && lParam && wParam != WM_MOUSEWHEEL &&
        *reinterpret_cast<uint8_t*>(ADDR_g_fullscreen) == 0 &&
        *reinterpret_cast<uint8_t*>(ADDR_gfApplicationActive) != 0 &&
        *reinterpret_cast<uint8_t*>(ADDR_fResizing) == 0) {
        HWND hwnd = *reinterpret_cast<HWND*>(ADDR_ghWindow);
        RECT cr = {};
        if (hwnd && GetWindowClientScreenRect(hwnd, &cr)) {
            int W = cr.right - cr.left;
            int H = cr.bottom - cr.top;
            if (W > 640 || H > 480) {
                const MOUSEHOOKSTRUCT* mhs = reinterpret_cast<const MOUSEHOOKSTRUCT*>(lParam);
                if (mhs->pt.x >= cr.left && mhs->pt.x < cr.right &&
                    mhs->pt.y >= cr.top  && mhs->pt.y < cr.bottom) {
                    MOUSEHOOKSTRUCT scaled = *mhs;
                    scaled.pt.x = cr.left + ScaleCoordToGame(mhs->pt.x - cr.left, W, 640);
                    scaled.pt.y = cr.top  + ScaleCoordToGame(mhs->pt.y - cr.top,  H, 480);
                    return g_origMouseHandler(code, wParam, reinterpret_cast<LPARAM>(&scaled));
                }
            }
        }
    }
    return g_origMouseHandler(code, wParam, lParam);
}

static void __cdecl Hook_QueueMouseWheelEvent(uint16_t ev, uint32_t usParam, uint32_t uiParam) {
    HWND hwnd = *reinterpret_cast<HWND*>(ADDR_ghWindow);
    RECT cr = {};
    if (hwnd && GetWindowClientScreenRect(hwnd, &cr)) {
        int W = cr.right - cr.left;
        int H = cr.bottom - cr.top;
        if (W > 0 && H > 0) {
            int sx = static_cast<int16_t>(uiParam & 0xFFFFu);
            int sy = static_cast<int16_t>((uiParam >> 16) & 0xFFFFu);
            int gx = ScaleCoordToGame(sx - cr.left, W, 640);
            int gy = ScaleCoordToGame(sy - cr.top,  H, 480);
            uiParam = (static_cast<uint32_t>(static_cast<uint16_t>(gy)) << 16) |
                       static_cast<uint32_t>(static_cast<uint16_t>(gx));
        }
    }
    GameQueueEvent(ev, usParam, uiParam);
}

static bool WriteJmpHook(uintptr_t targetAddr, void* hookFunc, const char* name);

static void InstallQoLFixes() {
    if (g_fixExitBeep) {
        ClearLauncherJunkErrorMsg();
        const uint8_t* sig = reinterpret_cast<const uint8_t*>(ADDR_SGPExit_CheckErrorMsg);
        if (sig[0] == 0xBF && sig[1] == 0xAC && sig[2] == 0x09 && sig[3] == 0x65 && sig[4] == 0x00) {
            WriteJmpHook(ADDR_SGPExit_CheckErrorMsg, &Hook_SGPExit_CheckErrorMsg, "SGPExit::CheckErrorMsg");
        } else {
            LogMsg("WARNING: SGPExit::CheckErrorMsg signature mismatch; skipping exit beep hook.");
        }
    }

    if (g_fixMouseScale) {
        const uint8_t* mhSig = reinterpret_cast<const uint8_t*>(ADDR_MouseHandler);
        if (mhSig[0] == 0x83 && mhSig[1] == 0xEC && mhSig[2] == 0x10 && mhSig[3] == 0x53 && mhSig[4] == 0x55) {
            g_mouseTrampoline = reinterpret_cast<uint8_t*>(
                VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
            if (g_mouseTrampoline) {
                std::memcpy(g_mouseTrampoline, mhSig, 5);
                g_mouseTrampoline[5] = 0xE9;
                int32_t backRel = static_cast<int32_t>(
                    (ADDR_MouseHandler + 5) - (reinterpret_cast<uintptr_t>(g_mouseTrampoline) + 10));
                std::memcpy(g_mouseTrampoline + 6, &backRel, 4);
                g_origMouseHandler = reinterpret_cast<MouseHandler_t>(g_mouseTrampoline);
                WriteJmpHook(ADDR_MouseHandler, &Hook_MouseHandler, "MouseHandler");
            }
        } else {
            LogMsg("WARNING: MouseHandler signature mismatch; skipping mouse handler scale hook.");
        }

        DWORD oldProt = 0;
        if (VirtualProtect(reinterpret_cast<void*>(ADDR_IAT_GetCursorPos), 8, PAGE_READWRITE, &oldProt)) {
            g_origGameGetCursorPos = *reinterpret_cast<GetCursorPos_t*>(ADDR_IAT_GetCursorPos);
            g_origGameSetCursorPos = *reinterpret_cast<SetCursorPos_t*>(ADDR_IAT_SetCursorPos);
            *reinterpret_cast<GetCursorPos_t*>(ADDR_IAT_GetCursorPos) = &Hook_GameGetCursorPos;
            *reinterpret_cast<SetCursorPos_t*>(ADDR_IAT_SetCursorPos) = &Hook_GameSetCursorPos;
            VirtualProtect(reinterpret_cast<void*>(ADDR_IAT_GetCursorPos), 8, oldProt, &oldProt);
            LogMsg("Hooked IAT GetCursorPos/SetCursorPos at 0x%08X/0x%08X for high-res mouse scaling",
                   ADDR_IAT_GetCursorPos, ADDR_IAT_SetCursorPos);
        }

        // Scale WM_MOUSEWHEEL screen coordinates into 640x480 game coordinates before QueueEvent
        const uint8_t* mwSig = reinterpret_cast<const uint8_t*>(ADDR_WndProc_CallQueueWheel);
        if (mwSig[0] == 0xE8 && mwSig[1] == 0x90 && mwSig[2] == 0x0A && mwSig[3] == 0x00 && mwSig[4] == 0x00) {
            DWORD oldP = 0;
            if (VirtualProtect(reinterpret_cast<void*>(ADDR_WndProc_CallQueueWheel), 5, PAGE_EXECUTE_READWRITE, &oldP)) {
                uint8_t* p = reinterpret_cast<uint8_t*>(ADDR_WndProc_CallQueueWheel);
                int32_t rel = static_cast<int32_t>(
                    reinterpret_cast<uintptr_t>(&Hook_QueueMouseWheelEvent) - (ADDR_WndProc_CallQueueWheel + 5));
                std::memcpy(p + 1, &rel, 4);
                VirtualProtect(reinterpret_cast<void*>(ADDR_WndProc_CallQueueWheel), 5, oldP, &oldP);
                FlushInstructionCache(GetCurrentProcess(), p, 5);
                LogMsg("Hooked WndProc::WM_MOUSEWHEEL->QueueEvent CALL at 0x%08X -> %p",
                       ADDR_WndProc_CallQueueWheel, &Hook_QueueMouseWheelEvent);
            }
        } else {
            LogMsg("WARNING: WM_MOUSEWHEEL CALL signature mismatch; skipping wheel coordinate hook.");
        }
    }
}

// ---------------------------------------------------------------------------
// Main Menu Overlay:
//   - Chinese hover / keyboard-focus tooltip for all 6 main menu buttons
//   - Top-left patch version label ("繁體中文補丁 v1.0.5") + clickable "[回報問題]"
//     opening GitHub Issues in the system default browser (handles fullscreen).
// ---------------------------------------------------------------------------
#ifdef WIZ8_TARGET_VANILLA124
static constexpr const wchar_t* kPatchVersionNum    = L"1.0.0";
static constexpr const wchar_t* kPatchVersionBanner = L"繁體中文寬螢幕版 v1.0";
#else
static constexpr const wchar_t* kPatchVersionNum    = L"1.0.5";
static constexpr const wchar_t* kPatchVersionBanner = L"繁體中文補丁 v1.0.5";
#endif
static constexpr const wchar_t* kReportButtonLabel  = L"回報問題";
static constexpr const wchar_t* kIssuesUrl          = L"https://github.com/RubberSoul1126/wizardry8-zhtw/issues";
static constexpr const wchar_t* kReleasesLatestUrl  = L"https://github.com/RubberSoul1126/wizardry8-zhtw/releases/latest";

// Background GitHub Release version check (runs at most once per process via WinHTTP)
// Widescreen track parses /releases.atom for "wide-v*" tags (independent of Fan-Patch v1.x).
static volatile LONG g_updateCheckStarted = 0;
static volatile LONG g_updateState        = 0; // 0 = idle/checking, 1 = done (no update / error), 2 = update available
static bool          g_updateResultLogged = false;
static wchar_t       g_updateButtonLabel[48] = L"";
static wchar_t       g_updateTargetUrl[256]  = L"";
static char          g_updateLogLine[192]    = "";

static bool ParseVersionTuple(const wchar_t* s, int out[4]) {
    out[0] = out[1] = out[2] = out[3] = 0;
    if (!s) return false;
    while (*s == L' ' || *s == L'\t' || *s == L'v' || *s == L'V') ++s;
    if (*s < L'0' || *s > L'9') return false;
    int idx = 0;
    while (*s && idx < 4) {
        if (*s < L'0' || *s > L'9') break;
        int val = 0;
        while (*s >= L'0' && *s <= L'9') {
            val = val * 10 + (*s - L'0');
            ++s;
        }
        out[idx++] = val;
        if (*s == L'.') ++s;
        else break;
    }
    return idx > 0;
}

static bool IsVersionNewer(const wchar_t* remoteVer, const wchar_t* localVer) {
    int r[4], l[4];
    if (!ParseVersionTuple(remoteVer, r) || !ParseVersionTuple(localVer, l)) return false;
    for (int i = 0; i < 4; ++i) {
        if (r[i] != l[i]) return r[i] > l[i];
    }
    return false;
}

static DWORD WINAPI UpdateCheckThreadProc(LPVOID) {
    LONG finalState = 1;
    std::snprintf(g_updateLogLine, sizeof(g_updateLogLine), "UpdateCheck: skipped or failed");

    HINTERNET hSession = WinHttpOpen(
        L"Wizardry8-zhtw/1.0.5",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!hSession) {
        hSession = WinHttpOpen(
            L"Wizardry8-zhtw/1.0.5",
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0);
    }

    if (hSession) {
        WinHttpSetTimeouts(hSession, 4000, 4000, 4000, 4000);
        HINTERNET hConnect = WinHttpConnect(hSession, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hConnect) {
#ifdef WIZ8_TARGET_VANILLA124
            // Independent Widescreen track: scan /releases.atom for "wide-v*" tags only
            // so Fan-Patch v1.x releases never cross-notify the Widescreen track.
            HINTERNET hRequest = WinHttpOpenRequest(
                hConnect,
                L"GET",
                L"/RubberSoul1126/wizardry8-zhtw/releases.atom",
                nullptr,
                WINHTTP_NO_REFERER,
                WINHTTP_DEFAULT_ACCEPT_TYPES,
                WINHTTP_FLAG_SECURE);
            if (hRequest) {
                if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                       WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hRequest, nullptr))
                {
                    DWORD statusCode = 0;
                    DWORD statusSize = sizeof(statusCode);
                    WinHttpQueryHeaders(
                        hRequest,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
                    if (statusCode == 200) {
                        std::string body;
                        body.reserve(16384);
                        char chunk[2048];
                        DWORD avail = 0;
                        while (body.size() < 65536 &&
                               WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0)
                        {
                            DWORD toRead = (avail < sizeof(chunk)) ? avail : static_cast<DWORD>(sizeof(chunk));
                            DWORD got = 0;
                            if (!WinHttpReadData(hRequest, chunk, toRead, &got) || got == 0) break;
                            body.append(chunk, got);
                        }

                        const char* needle = "/releases/tag/wide-v";
                        size_t needleLen = std::strlen(needle);
                        wchar_t bestVer[32] = {};
                        size_t pos = 0;
                        while ((pos = body.find(needle, pos)) != std::string::npos) {
                            pos += needleLen;
                            wchar_t cand[32] = {};
                            size_t ci = 0;
                            while (pos + ci < body.size() && ci + 1 < _countof(cand)) {
                                char c = body[pos + ci];
                                if ((c >= '0' && c <= '9') || c == '.') {
                                    cand[ci] = static_cast<wchar_t>(c);
                                    ++ci;
                                } else {
                                    break;
                                }
                            }
                            cand[ci] = L'\0';
                            if (cand[0] && (!bestVer[0] || IsVersionNewer(cand, bestVer))) {
                                wcscpy_s(bestVer, cand);
                            }
                        }

                        const wchar_t* localVer = g_simCurrentVer[0] ? g_simCurrentVer : kPatchVersionNum;
                        if (bestVer[0] && IsVersionNewer(bestVer, localVer)) {
                            swprintf_s(g_updateButtonLabel, L"有更新版 v%ls", bestVer);
                            swprintf_s(g_updateTargetUrl,
                                       L"https://github.com/RubberSoul1126/wizardry8-zhtw/releases/tag/wide-v%ls",
                                       bestVer);
                            finalState = 2;
                            std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                          "UpdateCheck (wide-v*): local=%ls remote=wide-v%ls -> UPDATE AVAILABLE",
                                          localVer, bestVer);
                        } else {
                            std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                          "UpdateCheck (wide-v*): local=%ls remote=%ls -> up-to-date",
                                          localVer, bestVer[0] ? bestVer : L"(none)");
                        }
                    } else {
                        std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                      "UpdateCheck (wide-v*): unexpected HTTP status=%lu", statusCode);
                    }
                } else {
                    std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                  "UpdateCheck (wide-v*): network request failed/timed out (err=%lu)", GetLastError());
                }
                WinHttpCloseHandle(hRequest);
            }
#else
            HINTERNET hRequest = WinHttpOpenRequest(
                hConnect,
                L"GET",
                L"/RubberSoul1126/wizardry8-zhtw/releases/latest",
                nullptr,
                WINHTTP_NO_REFERER,
                WINHTTP_DEFAULT_ACCEPT_TYPES,
                WINHTTP_FLAG_SECURE);
            if (hRequest) {
                DWORD redirPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
                WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirPolicy, sizeof(redirPolicy));

                if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                       WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hRequest, nullptr))
                {
                    DWORD statusCode = 0;
                    DWORD statusSize = sizeof(statusCode);
                    WinHttpQueryHeaders(
                        hRequest,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

                    wchar_t locBuf[512] = {};
                    DWORD locSize = sizeof(locBuf);
                    if ((statusCode >= 300 && statusCode < 400) &&
                        WinHttpQueryHeaders(
                            hRequest,
                            WINHTTP_QUERY_LOCATION,
                            WINHTTP_HEADER_NAME_BY_INDEX,
                            locBuf, &locSize, WINHTTP_NO_HEADER_INDEX))
                    {
                        const wchar_t* tagPos = wcsstr(locBuf, L"/releases/tag/");
                        if (tagPos) {
                            tagPos += 14; // length of "/releases/tag/"
                            wchar_t remoteTag[32] = {};
                            size_t ti = 0;
                            while (tagPos[ti] && tagPos[ti] != L'?' && tagPos[ti] != L'#' &&
                                   tagPos[ti] != L'/' && ti + 1 < _countof(remoteTag))
                            {
                                remoteTag[ti] = tagPos[ti];
                                ++ti;
                            }
                            remoteTag[ti] = L'\0';

                            const wchar_t* localVer = g_simCurrentVer[0] ? g_simCurrentVer : kPatchVersionNum;
                            if (IsVersionNewer(remoteTag, localVer)) {
                                if (remoteTag[0] == L'v' || remoteTag[0] == L'V') {
                                    swprintf_s(g_updateButtonLabel, L"有更新版 %ls", remoteTag);
                                } else {
                                    swprintf_s(g_updateButtonLabel, L"有更新版 v%ls", remoteTag);
                                }
                                finalState = 2;
                                std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                              "UpdateCheck: local=%ls remote=%ls -> UPDATE AVAILABLE",
                                              localVer, remoteTag);
                            } else {
                                std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                              "UpdateCheck: local=%ls remote=%ls -> up-to-date",
                                              localVer, remoteTag);
                            }
                        } else {
                            std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                          "UpdateCheck: redirect location has no /releases/tag/ (status=%lu)",
                                          statusCode);
                        }
                    } else {
                        std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                      "UpdateCheck: unexpected HTTP status=%lu", statusCode);
                    }
                } else {
                    std::snprintf(g_updateLogLine, sizeof(g_updateLogLine),
                                  "UpdateCheck: network request failed/timed out (err=%lu)", GetLastError());
                }
                WinHttpCloseHandle(hRequest);
            }
#endif
            WinHttpCloseHandle(hConnect);
        }
        WinHttpCloseHandle(hSession);
    }

    InterlockedExchange(&g_updateState, finalState);
    return 0;
}

static void StartUpdateCheckOnce() {
    if (!g_checkUpdate) {
        if (!g_updateResultLogged) {
            g_updateResultLogged = true;
            LogMsg("UpdateCheck: disabled via wiz8_zh_tw.ini (CheckUpdate=0)");
        }
        return;
    }
    if (InterlockedCompareExchange(&g_updateCheckStarted, 1, 0) == 0) {
        HANDLE hThread = CreateThread(nullptr, 0, UpdateCheckThreadProc, nullptr, 0, nullptr);
        if (hThread) {
            CloseHandle(hThread);
        }
    }
}

static bool     g_mmActive            = false;
static bool     g_mmBgValid           = false;
static uint16_t g_mmCleanBg[640 * 480];
static int32_t  g_mmLastItem          = -2;
static int32_t  g_mmLastReportHover   = -1;
static int32_t  g_mmLastUpdateHover   = -1;
static int32_t  g_mmLastUpdateVisible = -1;
static bool     g_mmLastDialogOpen    = false;
static bool     g_mmReportPressed     = false;
static bool     g_mmUpdatePressed     = false;
static bool     g_mmNeedRedraw        = false;
static RECT     g_mmLastTipRect       = { 0, 0, 0, 0 };
static RECT     g_mmReportRect        = { 0, 0, 0, 0 };
static RECT     g_mmUpdateRect        = { 0, 0, 0, 0 };
static RECT     g_mmTopBarRect        = { 0, 0, 0, 0 };

static const struct { int top; int bottom; int tipX; const wchar_t* tip; } kMainMenuItems[6] = {
    { 0x08A, 0x0B1, 462, L"觀賞序章動畫" },
    { 0x0BB, 0x0E1, 496, L"開始新遊戲 (S)" },
    { 0x0EB, 0x112, 444, L"讀取存檔 (L)" },
    { 0x11C, 0x145, 408, L"製作人員名單" },
    { 0x14F, 0x193, 412, L"系統設定 (O)" },
    { 0x1A7, 0x1D3, 374, L"離開遊戲 (Esc)" },
};

static void CaptureMainMenuCleanBg() {
    uint32_t pitch = 0;
    uint8_t* surf = GameLockSurface(SURFACE_FRAME_BUFFER, &pitch);
    if (!surf) return;
    for (int y = 0; y < 480; ++y) {
        std::memcpy(g_mmCleanBg + y * 640, surf + y * pitch, 640 * sizeof(uint16_t));
    }
    GameUnlockSurface(SURFACE_FRAME_BUFFER);
    g_mmBgValid = true;
}

static void RestoreMainMenuRect(const RECT& r) {
    if (!g_mmBgValid || r.right <= r.left || r.bottom <= r.top) return;
    int x0 = (r.left < 0) ? 0 : r.left;
    int y0 = (r.top  < 0) ? 0 : r.top;
    int x1 = (r.right  > 640) ? 640 : r.right;
    int y1 = (r.bottom > 480) ? 480 : r.bottom;
    if (x1 <= x0 || y1 <= y0) return;

    uint32_t pitch = 0;
    uint8_t* surf = GameLockSurface(SURFACE_FRAME_BUFFER, &pitch);
    if (!surf) return;
    for (int y = y0; y < y1; ++y) {
        uint16_t* dst = reinterpret_cast<uint16_t*>(surf + y * pitch) + x0;
        std::memcpy(dst, g_mmCleanBg + y * 640 + x0, static_cast<size_t>(x1 - x0) * sizeof(uint16_t));
    }
    GameUnlockSurface(SURFACE_FRAME_BUFFER);
    GameInvalidate(x0, y0, x1, y1, 0);
}

static inline uint16_t BlendDark16(uint16_t bg, uint16_t fill) {
    // 25% background + 75% dark fill (fast shift-blend, works for 565 & 555)
    EnsurePixelFormat16();
    if (g_pf16.is565) {
        int r = (((bg >> 11) & 31) + 3 * ((fill >> 11) & 31)) >> 2;
        int g = (((bg >>  5) & 63) + 3 * ((fill >>  5) & 63)) >> 2;
        int b = (( bg        & 31) + 3 * ( fill        & 31)) >> 2;
        return static_cast<uint16_t>((r << 11) | (g << 5) | b);
    } else {
        int r = (((bg >> 10) & 31) + 3 * ((fill >> 10) & 31)) >> 2;
        int g = (((bg >>  5) & 31) + 3 * ((fill >>  5) & 31)) >> 2;
        int b = (( bg        & 31) + 3 * ( fill        & 31)) >> 2;
        return static_cast<uint16_t>((r << 10) | (g << 5) | b);
    }
}

static constexpr int32_t kMainMenuOverlayFontIdx = 126;

static FontColorProfile MainMenuFontProfile() {
    FontColorProfile prof = {};
    prof.inkedMinY = 0;
    prof.inkedMaxY = 10;
    prof.inkedHeight = 10;
    prof.isDarkInkFont = false;
    return prof;
}

static int MeasureMainMenuGdiText(const wchar_t* text, int px) {
    FontColorProfile prof = MainMenuFontProfile();
    int total = 0;
    EnterCriticalSection(&g_cacheCS);
    for (const wchar_t* p = text; *p; ++p) {
        const CachedGlyph& g = GetCachedGlyph(kMainMenuOverlayFontIdx, px, prof, *p);
        total += g.advance;
    }
    LeaveCriticalSection(&g_cacheCS);
    return total;
}

static void DrawMainMenuBoxWithText(
    const RECT& box, uint32_t fillRGB, uint32_t borderRGB, uint32_t textRGB,
    int32_t fontIdx, const wchar_t* text, int32_t padX)
{
    (void)fontIdx;
    int x0 = (box.left < 0) ? 0 : box.left;
    int y0 = (box.top  < 0) ? 0 : box.top;
    int x1 = (box.right  > 640) ? 640 : box.right;
    int y1 = (box.bottom > 480) ? 480 : box.bottom;
    if (x1 <= x0 || y1 <= y0) return;

    uint16_t fill16   = GameGet16BPPColor(fillRGB);
    uint16_t border16 = GameGet16BPPColor(borderRGB);
    uint16_t text16   = GameGet16BPPColor(textRGB);

    uint32_t pitch = 0;
    uint8_t* surf = GameLockSurface(SURFACE_FRAME_BUFFER, &pitch);
    if (!surf) return;

    for (int y = y0; y < y1; ++y) {
        uint16_t* row = reinterpret_cast<uint16_t*>(surf + y * pitch);
        for (int x = x0; x < x1; ++x) {
            bool isEdge = (x == x0 || x == x1 - 1 || y == y0 || y == y1 - 1);
            row[x] = isEdge ? border16 : BlendDark16(row[x], fill16);
        }
    }

    // Render all characters (CJK + ASCII like "v1.0.3" / "(L)") via uniform non-bold GDI glyphs
    const int kMenuPx = 11;
    FontColorProfile prof = MainMenuFontProfile();
    int tx = x0 + padX;
    int ty = y0 + ((y1 - y0) - kMenuPx) / 2;
    if (ty < y0 + 1) ty = y0 + 1;

    SGPRect clip = { x0 + 1, y0 + 1, x1 - 1, y1 - 1 };

    EnterCriticalSection(&g_cacheCS);
    for (const wchar_t* p = text; *p; ++p) {
        const CachedGlyph& g = GetCachedGlyph(kMainMenuOverlayFontIdx, kMenuPx, prof, *p);
        BlitGlyph16(reinterpret_cast<uint16_t*>(surf), pitch, tx, ty, g, &clip, text16, 0x0001, true);
        tx += g.advance;
    }
    LeaveCriticalSection(&g_cacheCS);

    GameUnlockSurface(SURFACE_FRAME_BUFFER);
    GameInvalidate(x0, y0, x1, y1, 0);
}

static void RedrawMainMenuTopBar(bool reportHover, bool updateVisible, bool updateHover) {
    const int kMenuPx = 11;
    int verW = MeasureMainMenuGdiText(kPatchVersionBanner, kMenuPx);
    int btnW = MeasureMainMenuGdiText(kReportButtonLabel,  kMenuPx);
    if (verW < 60) verW = 96;
    if (btnW < 30) btnW = 48;

    int btnBoxW = btnW + 12;
    int verBoxW = verW + 10;
    int y0 = 457;
    int y1 = 475;

    RECT btnRect = { 634 - btnBoxW, y0, 634, y1 };
    RECT verRect = { btnRect.left - 6 - verBoxW, y0, btnRect.left - 6, y1 };
    g_mmReportRect = btnRect;
    g_mmTopBarRect = { verRect.left, verRect.top, btnRect.right, btnRect.bottom };

    RestoreMainMenuRect(g_mmTopBarRect);
    DrawMainMenuBoxWithText(
        verRect,
        RGB(18, 16, 14), RGB(115, 96, 62), RGB(228, 220, 198),
        0, kPatchVersionBanner, 5);
    DrawMainMenuBoxWithText(
        btnRect,
        reportHover ? RGB(54, 42, 20) : RGB(24, 20, 16),
        reportHover ? RGB(255, 224, 120) : RGB(180, 145, 76),
        reportHover ? RGB(255, 240, 165) : RGB(242, 212, 130),
        0, kReportButtonLabel, 6);

    // Optional update notification button directly above "[回報問題]"
    RestoreMainMenuRect(g_mmUpdateRect);
    if (updateVisible && g_updateButtonLabel[0]) {
        int updW    = MeasureMainMenuGdiText(g_updateButtonLabel, kMenuPx);
        if (updW < 44) updW = 64;
        int updBoxW = updW + 12;
        RECT updRect = { 634 - updBoxW, y0 - 22, 634, y0 - 4 }; // y = 435..453
        g_mmUpdateRect = updRect;
        RestoreMainMenuRect(g_mmUpdateRect);
        DrawMainMenuBoxWithText(
            updRect,
            updateHover ? RGB(88, 54, 18) : RGB(54, 34, 14),
            updateHover ? RGB(255, 232, 130) : RGB(255, 196, 72),
            updateHover ? RGB(255, 250, 214) : RGB(255, 236, 158),
            0, g_updateButtonLabel, 6);
    } else {
        g_mmUpdateRect = { 0, 0, 0, 0 };
    }
}

static void RedrawMainMenuTooltip(int32_t item) {
    RestoreMainMenuRect(g_mmLastTipRect);
    g_mmLastTipRect = { 0, 0, 0, 0 };
    if (item < 0 || item > 5) return;

    const int kMenuPx = 11;
    const wchar_t* tip = kMainMenuItems[item].tip;
    if (item == 2 && *reinterpret_cast<uint8_t*>(ADDR_g_main_menu_has_save_games) == 0) {
        tip = L"尚無存檔";
    }

    int textW = MeasureMainMenuGdiText(tip, kMenuPx);
    int boxW  = textW + 14;
    int boxH  = 21;
    int x0    = kMainMenuItems[item].tipX;
    if (x0 + boxW > 634) x0 = 634 - boxW;
    int midY  = (kMainMenuItems[item].top + kMainMenuItems[item].bottom) / 2;
    int y0    = midY - boxH / 2;
    if (item == 5 && y0 + boxH > 455) y0 = 455 - boxH;
    if (y0 < 24) y0 = 24;
    if (y0 + boxH > 475) y0 = 475 - boxH;

    RECT box = { x0, y0, x0 + boxW, y0 + boxH };
    DrawMainMenuBoxWithText(
        box,
        RGB(18, 16, 14), RGB(210, 174, 96), RGB(252, 244, 216),
        0, tip, 7);
    g_mmLastTipRect = box;
}

static void OpenUrlInDefaultBrowser(const wchar_t* url, const char* tag) {
#ifdef WIZ8_TARGET_VANILLA124
    LogMsg("MainMenu: opening %s URL (vanilla/widescreen)", tag);
    ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
#else
    HWND hwnd = *reinterpret_cast<HWND*>(ADDR_ghWindow);
    uint8_t isFull = *reinterpret_cast<uint8_t*>(ADDR_g_fullscreen);
    LogMsg("MainMenu: opening %s URL (fullscreen=%u)", tag, static_cast<unsigned>(isFull));
    if (isFull && hwnd) {
        ShowWindow(hwnd, SW_MINIMIZE);
    }
    ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

static void __cdecl Hook_MainMenuEnter_AfterInit() {
    using VoidFn_t = void (__cdecl*)();
    reinterpret_cast<VoidFn_t>(ADDR_UpdateHeldItemCursor)();

    StartUpdateCheckOnce();

    CaptureMainMenuCleanBg();
    g_mmActive            = true;
    g_mmLastItem          = -2;
    g_mmLastReportHover   = -1;
    g_mmLastUpdateHover   = -1;
    g_mmLastUpdateVisible = -1;
    g_mmLastDialogOpen    = false;
    g_mmReportPressed     = false;
    g_mmUpdatePressed     = false;
    g_mmNeedRedraw        = true;
    g_mmLastTipRect       = { 0, 0, 0, 0 };
    g_mmUpdateRect        = { 0, 0, 0, 0 };

    bool updVis = (InterlockedCompareExchange(&g_updateState, 0, 0) == 2);
    uint16_t sel = *reinterpret_cast<uint16_t*>(ADDR_g_main_menu_selected_item);
    int32_t item = (sel <= 5) ? static_cast<int32_t>(sel) : -1;
    RedrawMainMenuTooltip(item);
    RedrawMainMenuTopBar(false, updVis, false);
    g_mmLastItem          = item;
    g_mmLastReportHover   = 0;
    g_mmLastUpdateHover   = 0;
    g_mmLastUpdateVisible = updVis ? 1 : 0;
    g_mmNeedRedraw        = false;
}

static void __cdecl Hook_MainMenuFrame_RenderFrame() {
    using VoidFn_t  = void (__cdecl*)();
    using GetPos_t  = void (__cdecl*)(POINT*);
    using MsgAct_t  = uint8_t (__cdecl*)();

#ifdef WIZ8_TARGET_VANILLA124
    // Under wiz8-widescreen, wiz8hy.dll replaces MainMenuScreenEnter/Leave, so we
    // lazily initialize on entry / re-entry (frame gap > 350 ms).
    static DWORD s_mmLastFrameTick = 0;
    DWORD nowTick = GetTickCount();
    if (!g_mmActive || (nowTick - s_mmLastFrameTick) > 350) {
        StartUpdateCheckOnce();
        CaptureMainMenuCleanBg();
        g_mmActive            = true;
        g_mmLastItem          = -2;
        g_mmLastReportHover   = -1;
        g_mmLastUpdateHover   = -1;
        g_mmLastUpdateVisible = -1;
        g_mmLastDialogOpen    = false;
        g_mmReportPressed     = false;
        g_mmUpdatePressed     = false;
        g_mmNeedRedraw        = true;
        g_mmLastTipRect       = { 0, 0, 0, 0 };
        g_mmUpdateRect        = { 0, 0, 0, 0 };
    }
    s_mmLastFrameTick = nowTick;
#endif

    if (g_mmActive) {
        LONG updState = InterlockedCompareExchange(&g_updateState, 0, 0);
        if (updState != 0 && !g_updateResultLogged) {
            g_updateResultLogged = true;
            LogMsg("%s", g_updateLogLine);
        }
        bool updVis = (updState == 2);

        bool dialogOpen = (*reinterpret_cast<void**>(ADDR_g_main_menu_dialog) != nullptr) ||
                          (reinterpret_cast<MsgAct_t>(ADDR_IsMessageBoxActive)() != 0);
        if (dialogOpen) {
            g_mmLastDialogOpen = true;
            g_mmReportPressed  = false;
            g_mmUpdatePressed  = false;
        } else {
            if (g_mmLastDialogOpen) {
                // Modal dialog just closed and game redrew background + buttons; recapture clean bg
                CaptureMainMenuCleanBg();
                g_mmLastDialogOpen  = false;
                g_mmNeedRedraw      = true;
                g_mmLastTipRect     = { 0, 0, 0, 0 };
            }

            POINT pt = { -1, -1 };
            reinterpret_cast<GetPos_t>(ADDR_SGPMouseGetPos)(&pt);
            bool inReport = (pt.x >= g_mmReportRect.left && pt.x < g_mmReportRect.right &&
                             pt.y >= g_mmReportRect.top  && pt.y < g_mmReportRect.bottom);
            bool inUpdate = updVis &&
                            (pt.x >= g_mmUpdateRect.left && pt.x < g_mmUpdateRect.right &&
                             pt.y >= g_mmUpdateRect.top  && pt.y < g_mmUpdateRect.bottom);

            HWND hwnd = *reinterpret_cast<HWND*>(ADDR_ghWindow);
            bool isFg = (hwnd && GetForegroundWindow() == hwnd);
            bool lDown = isFg && ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
            if (lDown && inReport && !g_mmReportPressed) {
                g_mmReportPressed = true;
            } else if (!lDown && g_mmReportPressed) {
                g_mmReportPressed = false;
                if (inReport) {
                    OpenUrlInDefaultBrowser(kIssuesUrl, "GitHub Issues");
                }
            } else if (!isFg) {
                g_mmReportPressed = false;
            }

            if (lDown && inUpdate && !g_mmUpdatePressed) {
                g_mmUpdatePressed = true;
            } else if (!lDown && g_mmUpdatePressed) {
                g_mmUpdatePressed = false;
                if (inUpdate) {
                    const wchar_t* targetUrl = g_updateTargetUrl[0] ? g_updateTargetUrl : kReleasesLatestUrl;
                    OpenUrlInDefaultBrowser(targetUrl, "GitHub Releases");
                }
            } else if (!isFg || !updVis) {
                g_mmUpdatePressed = false;
            }

            uint16_t sel = *reinterpret_cast<uint16_t*>(ADDR_g_main_menu_selected_item);
            int32_t item = (sel <= 5) ? static_cast<int32_t>(sel) : -1;

            bool itemChanged = (item != g_mmLastItem);
            if (g_mmNeedRedraw || itemChanged) {
                RedrawMainMenuTooltip(item);
                g_mmLastItem = item;
            }
            // Redraw bottom-right bar whenever menu selection changes too, because
            // the game's wide EXIT button sprite overlaps the left edge of the version badge.
            bool barChanged = g_mmNeedRedraw || itemChanged ||
                              static_cast<int32_t>(inReport) != g_mmLastReportHover ||
                              static_cast<int32_t>(inUpdate) != g_mmLastUpdateHover ||
                              static_cast<int32_t>(updVis)   != g_mmLastUpdateVisible;
            if (barChanged) {
                RedrawMainMenuTopBar(inReport, updVis, inUpdate);
                g_mmLastReportHover   = static_cast<int32_t>(inReport);
                g_mmLastUpdateHover   = static_cast<int32_t>(inUpdate);
                g_mmLastUpdateVisible = updVis ? 1 : 0;
            }
            g_mmNeedRedraw = false;
        }
    }

    reinterpret_cast<VoidFn_t>(ADDR_RenderFrame)();
}

static void __cdecl Hook_MainMenuLeave_ResetRegions() {
    using VoidFn_t = void (__cdecl*)();
    g_mmActive        = false;
    g_mmReportPressed = false;
    g_mmUpdatePressed = false;
    g_mmLastTipRect   = { 0, 0, 0, 0 };
    reinterpret_cast<VoidFn_t>(ADDR_ResetRegions)();
}

static void InstallMainMenuHooks() {
    auto patchCall = [](uintptr_t site, void* target, const char* label) {
        DWORD oldP = 0;
        if (VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &oldP)) {
            uint8_t* p = reinterpret_cast<uint8_t*>(site);
            int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) - (site + 5));
            std::memcpy(p + 1, &rel, 4);
            VirtualProtect(reinterpret_cast<void*>(site), 5, oldP, &oldP);
            FlushInstructionCache(GetCurrentProcess(), p, 5);
            LogMsg("Hooked %s CALL at 0x%08X -> %p", label, site, target);
        }
    };
#ifdef WIZ8_TARGET_VANILLA124
    const uint8_t* s2 = reinterpret_cast<const uint8_t*>(ADDR_MainMenuFrame_CallRender);
    if (s2[0] != 0xE8) {
        LogMsg("WARNING: MainMenuFrame CALL signature mismatch (%02X); skipping MainMenu hook.", s2[0]);
        return;
    }
    patchCall(ADDR_MainMenuFrame_CallRender, &Hook_MainMenuFrame_RenderFrame, "MainMenuFrame::RenderFrame");
#else
    const uint8_t* s1 = reinterpret_cast<const uint8_t*>(ADDR_MainMenuEnter_CallUpdCur);
    const uint8_t* s2 = reinterpret_cast<const uint8_t*>(ADDR_MainMenuFrame_CallRender);
    const uint8_t* s3 = reinterpret_cast<const uint8_t*>(ADDR_MainMenuLeave_CallResetReg);
    if (s1[0] != 0xE8 || s2[0] != 0xE8 || s3[0] != 0xE8) {
        LogMsg("WARNING: MainMenu CALL signature mismatch (%02X %02X %02X); skipping MainMenu hooks.",
               s1[0], s2[0], s3[0]);
        return;
    }
    patchCall(ADDR_MainMenuEnter_CallUpdCur,   &Hook_MainMenuEnter_AfterInit,   "MainMenuEnter::UpdateHeldItemCursor");
    patchCall(ADDR_MainMenuFrame_CallRender,   &Hook_MainMenuFrame_RenderFrame, "MainMenuFrame::RenderFrame");
    patchCall(ADDR_MainMenuLeave_CallResetReg, &Hook_MainMenuLeave_ResetRegions,"MainMenuLeave::ResetRegions");
#endif
}

// ---------------------------------------------------------------------------
// Detour Installer (5-byte relative JMP)
// ---------------------------------------------------------------------------
static bool WriteJmpHook(uintptr_t targetAddr, void* hookFunc, const char* name) {
    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(targetAddr), 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
        LogMsg("ERROR: VirtualProtect failed for %s at 0x%08X", name, targetAddr);
        return false;
    }
    uint8_t* p = reinterpret_cast<uint8_t*>(targetAddr);
    int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(hookFunc) - (targetAddr + 5));
    p[0] = 0xE9;
    std::memcpy(p + 1, &rel, 4);
    VirtualProtect(reinterpret_cast<void*>(targetAddr), 5, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    LogMsg("Hooked %s at 0x%08X -> %p", name, targetAddr, hookFunc);
    return true;
}

static void InstallFontHooks() {
    // Verify we are inside Wiz8_v128.exe build 6735 (mprintf starts with 81 EC 10 04 00 00)
    const uint8_t* sig = reinterpret_cast<const uint8_t*>(ADDR_mprintf);
    if (sig[0] != 0x81 || sig[1] != 0xEC || sig[2] != 0x10 || sig[3] != 0x04) {
        LogMsg("WARNING: Wiz8_v128.exe signature mismatch at 0x%08X (%02X %02X %02X %02X); skipping hooks.",
               ADDR_mprintf, sig[0], sig[1], sig[2], sig[3]);
        return;
    }

    WriteJmpHook(ADDR_StringPixLengthArg,           &Hook_StringPixLengthArg,           "StringPixLengthArg");
    WriteJmpHook(ADDR_StringNPixLength,             &Hook_StringNPixLength,             "StringNPixLength");
    WriteJmpHook(ADDR_StringPixLength,              &Hook_StringPixLength,              "StringPixLength");
    WriteJmpHook(ADDR_mprintf,                      &Hook_mprintf,                      "mprintf");
    WriteJmpHook(ADDR_VarFindFontRightCoordinates,  &Hook_VarFindFontRightCoordinates,  "VarFindFontRightCoordinates");
    WriteJmpHook(ADDR_VarFindFontCenterCoordinates, &Hook_VarFindFontCenterCoordinates, "VarFindFontCenterCoordinates");
#ifdef WIZ8_TARGET_VANILLA124
    // Under wiz8-widescreen, wiz8hy.dll transplants gprintf (0x00407650) at WinMain
    // and internal wiz8hy.dll callers (portraits, journal, dialog buttons, options)
    // call wiz8hy.dll!gprintf directly. Follow the E9 jump at 0x00407650 and hook
    // wiz8hy.dll!gprintf too so every caller renders CJK!
    {
        const uint8_t* gp = reinterpret_cast<const uint8_t*>(ADDR_gprintf);
        if (gp[0] == 0xE9) {
            int32_t rel = 0;
            std::memcpy(&rel, gp + 1, 4);
            uintptr_t hyGprintf = ADDR_gprintf + 5 + rel;
            if (hyGprintf != reinterpret_cast<uintptr_t>(&Hook_gprintf)) {
                LogMsg("Detected wiz8hy.dll transplanted gprintf at 0x%08X; hooking it too.", hyGprintf);
                WriteJmpHook(hyGprintf, &Hook_gprintf, "wiz8hy::gprintf");
            }
        }
    }
#endif
    WriteJmpHook(ADDR_gprintf,                      &Hook_gprintf,                      "gprintf");
    WriteJmpHook(ADDR_gprintfDirty,                 &Hook_gprintfDirty,                 "gprintfDirty");
    WriteJmpHook(ADDR_gprintf_buffer,               &Hook_gprintf_buffer,               "gprintf_buffer");
    WriteJmpHook(ADDR_mprintf_buffer,               &Hook_mprintf_buffer,               "mprintf_buffer");

    // CJK line-wrapping hooks (verify exact signatures before patching)
    const uint8_t* ulSig = reinterpret_cast<const uint8_t*>(ADDR_W8TextBuffer_UpdateLayout);
    if (ulSig[0] == 0x83 && ulSig[1] == 0xEC && ulSig[2] == 0x10 && ulSig[3] == 0x55) {
        WriteJmpHook(ADDR_W8TextBuffer_UpdateLayout, &Hook_W8TextBuffer_UpdateLayout, "W8TextBuffer::UpdateLayout");
    } else {
        LogMsg("WARNING: W8TextBuffer::UpdateLayout signature mismatch; skipping wrap hook.");
    }

    const uint8_t* snSig = reinterpret_cast<const uint8_t*>(ADDR_ShowNotice_WordBreak);
    if (snSig[0] == 0x66 && snSig[1] == 0x3D && snSig[2] == 0x20 && snSig[3] == 0x00) {
        WriteJmpHook(ADDR_ShowNotice_WordBreak, &Hook_ShowNotice_WordBreak, "ShowNotice::WordBreak");
    } else {
        LogMsg("WARNING: ShowNotice::WordBreak signature mismatch; skipping wrap hook.");
    }

    const uint8_t* cdSig = reinterpret_cast<const uint8_t*>(ADDR_ConfirmDialog_WrapText);
    if (cdSig[0] == 0xB8 && cdSig[1] == 0x18 && cdSig[2] == 0x40 && cdSig[3] == 0x00 && cdSig[4] == 0x00) {
        WriteJmpHook(ADDR_ConfirmDialog_WrapText, &Hook_ConfirmDialog_WrapText, "ConfirmDialog::WrapText");
    } else {
        LogMsg("WARNING: ConfirmDialog::WrapText signature mismatch; skipping confirm dialog wrap hook.");
    }

    const uint8_t* mwtSig = reinterpret_cast<const uint8_t*>(ADDR_MeasureWrappedText);
    const uint8_t* dwtSig = reinterpret_cast<const uint8_t*>(ADDR_DrawWrappedText);
    if (mwtSig[0] == 0x81 && mwtSig[1] == 0xEC && mwtSig[2] == 0x1C && mwtSig[3] == 0x0A &&
        dwtSig[0] == 0x81 && dwtSig[1] == 0xEC && dwtSig[2] == 0xA0 && dwtSig[3] == 0x01) {
        WriteJmpHook(ADDR_MeasureWrappedText, &Hook_MeasureWrappedText, "PortraitQuote::MeasureWrappedText");
        WriteJmpHook(ADDR_DrawWrappedText,    &Hook_DrawWrappedText,    "PortraitQuote::DrawWrappedText");
    } else {
        LogMsg("WARNING: PortraitQuote Measure/DrawWrappedText signature mismatch (%02X %02X %02X %02X / %02X %02X %02X %02X); skipping bubble wrap hooks.",
               mwtSig[0], mwtSig[1], mwtSig[2], mwtSig[3], dwtSig[0], dwtSig[1], dwtSig[2], dwtSig[3]);
    }

    // NPC dialogue keyword list display localization + multi-line wrapping hooks
    const uint8_t* callCtorSig = reinterpret_cast<const uint8_t*>(ADDR_DialogTextArea_CallEntryCtor);
    const uint8_t* dtorSig     = reinterpret_cast<const uint8_t*>(ADDR_W8DialogTextEntry_Dtor);
    const uint8_t* copySig     = reinterpret_cast<const uint8_t*>(ADDR_W8TextBuffer_CopyTextTo);
    const uint8_t* sdSig       = reinterpret_cast<const uint8_t*>(ADDR_DialogTextArea_ScrollDown);
    const uint8_t* htSig       = reinterpret_cast<const uint8_t*>(ADDR_DialogTextArea_HitTestEntry);
    const uint8_t* usSig       = reinterpret_cast<const uint8_t*>(ADDR_DialogTextArea_UpdateSelPt);
    if (callCtorSig[0] == 0xE8 && callCtorSig[1] == 0xDA && callCtorSig[2] == 0xF8 &&
        dtorSig[0] == 0xC7 && dtorSig[1] == 0x01 &&
        dtorSig[2] == static_cast<uint8_t>(ADDR_W8DialogTextEntry_Vtable & 0xFF) &&
        dtorSig[3] == static_cast<uint8_t>((ADDR_W8DialogTextEntry_Vtable >> 8) & 0xFF) &&
        copySig[0] == 0x8B && copySig[1] == 0x41 && copySig[2] == 0x34 && copySig[3] == 0x8B) {
        DWORD oldProt = 0;
        if (VirtualProtect(reinterpret_cast<void*>(ADDR_DialogTextArea_CallEntryCtor), 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
            uint8_t* p = reinterpret_cast<uint8_t*>(ADDR_DialogTextArea_CallEntryCtor);
            int32_t rel = static_cast<int32_t>(
                reinterpret_cast<uintptr_t>(&Hook_CreateDialogTextEntry) - (ADDR_DialogTextArea_CallEntryCtor + 5));
            p[0] = 0xE8; // preserve CALL instruction
            std::memcpy(p + 1, &rel, 4);
            VirtualProtect(reinterpret_cast<void*>(ADDR_DialogTextArea_CallEntryCtor), 5, oldProt, &oldProt);
            FlushInstructionCache(GetCurrentProcess(), p, 5);
            LogMsg("Hooked W8DialogTextArea::AddEntry->EntryCtor CALL at 0x%08X -> %p",
                   ADDR_DialogTextArea_CallEntryCtor, &Hook_CreateDialogTextEntry);
        }
        WriteJmpHook(ADDR_W8DialogTextEntry_Dtor, &Hook_W8DialogTextEntry_Dtor, "W8DialogTextEntry::~dtor");
        WriteJmpHook(ADDR_W8TextBuffer_CopyTextTo, &Hook_W8TextBuffer_CopyTextTo, "W8TextBuffer::CopyTextTo");
        // Widen W8NpcDialogueTextController::text_area right edge from 118px to 134px
        auto patchCall5 = [](uintptr_t site, void* target, const char* label) {
            const uint8_t* sig = reinterpret_cast<const uint8_t*>(site);
            if (sig[0] != 0xE8) return;
            DWORD oldP = 0;
            if (VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &oldP)) {
                uint8_t* p = reinterpret_cast<uint8_t*>(site);
                int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) - (site + 5));
                std::memcpy(p + 1, &rel, 4);
                VirtualProtect(reinterpret_cast<void*>(site), 5, oldP, &oldP);
                FlushInstructionCache(GetCurrentProcess(), p, 5);
                LogMsg("Hooked %s CALL at 0x%08X -> %p", label, site, target);
            }
        };
#ifndef WIZ8_TARGET_VANILLA124
        patchCall5(ADDR_NpcCtrl_CallCfgCtor,     &Hook_NpcKeywordArea_Configure, "NpcCtrl::ctor->Configure");
        patchCall5(ADDR_NpcCtrl_CallCfgExpand,   &Hook_NpcKeywordArea_Configure, "NpcCtrl::Expand->Configure");
        patchCall5(ADDR_NpcCtrl_CallCfgCollapse, &Hook_NpcKeywordArea_Configure, "NpcCtrl::Collapse->Configure");
#endif
        if (sdSig[0] == 0x83 && sdSig[1] == 0xEC && sdSig[2] == 0x0C &&
            htSig[0] == 0x51 && htSig[1] == 0x53 && htSig[2] == 0x55 &&
            usSig[0] == 0x83 && usSig[1] == 0xEC && usSig[2] == 0x0C) {
            WriteJmpHook(ADDR_DialogTextArea_ScrollDown,   &Hook_DialogTextArea_ScrollDown,             "W8DialogTextArea::ScrollDown");
            WriteJmpHook(ADDR_DialogTextArea_HitTestEntry, &Hook_DialogTextArea_HitTestEntry,           "W8DialogTextArea::HitTestEntry");
            WriteJmpHook(ADDR_DialogTextArea_UpdateSelPt,  &Hook_DialogTextArea_UpdateSelectionFromPoint,"W8DialogTextArea::UpdateSelectionFromPoint");
        }
    } else {
        LogMsg("WARNING: Keyword list hook signature mismatch; skipping keyword list hooks.");
    }

    // NSF NPC script UTF-8 hooks
    const uint8_t* nsfSig = reinterpret_cast<const uint8_t*>(ADDR_ReadNpcSubquote);
    if (nsfSig[0] == 0x25 && nsfSig[1] == 0xFF && nsfSig[2] == 0xFF && nsfSig[3] == 0x00) {
        WriteJmpHook(ADDR_ReadNpcSubquote, &Hook_ReadNpcSubquote, "ReadNpcScriptQuote::Subquote");
        DWORD oldProt = 0;
        if (VirtualProtect(reinterpret_cast<void*>(ADDR_IAT_swprintf), 4, PAGE_READWRITE, &oldProt)) {
            *reinterpret_cast<Swprintf_t*>(ADDR_IAT_swprintf) = &Hook_Swprintf;
            VirtualProtect(reinterpret_cast<void*>(ADDR_IAT_swprintf), 4, oldProt, &oldProt);
            LogMsg("Hooked IAT swprintf at 0x%08X -> %p", ADDR_IAT_swprintf, &Hook_Swprintf);
        }
    } else {
        LogMsg("WARNING: ReadNpcScriptQuote signature mismatch; skipping NSF UTF-8 hook.");
    }

#ifndef WIZ8_TARGET_VANILLA124
    InstallQoLFixes();
#endif
    InstallMainMenuHooks();
    LogMsg("All Font + CJK wrap + NSF UTF-8 + MainMenu hooks installed! FontFace=%ls JournalFace=%ls", g_fontFace, g_journalFace);
}

// ---------------------------------------------------------------------------
// Optional Runtime Diagnostics (enabled ONLY when [Debug] DiagTrace=1)
// Traces startup mouse/cursor state + exit sound/exception/process calls.
// ---------------------------------------------------------------------------
static CRITICAL_SECTION g_diagCS;
static bool             g_diagCSInit     = false;
static FILE*            g_diagFile       = nullptr;
static DWORD            g_diagStartTick  = 0;
static volatile LONG    g_diagStop       = 0;
static volatile LONG    g_diagVehCount   = 0;
static volatile LONG    g_diagShowCurCnt = 0;
static PVOID            g_diagVehHandle  = nullptr;
static uint8_t*         g_diagTrampPool  = nullptr;
static size_t           g_diagTrampOff   = 0;

static void DiagLog(const char* fmt, ...) {
    if (!g_diagTrace || !g_diagCSInit) return;
    EnterCriticalSection(&g_diagCS);
    if (!g_diagFile) {
        fopen_s(&g_diagFile, "wiz8_zh_tw_diag.log", "w");
    }
    if (g_diagFile) {
        DWORD dt = GetTickCount() - g_diagStartTick;
        fprintf(g_diagFile, "[+%06lu ms][tid=%lu] ", dt, GetCurrentThreadId());
        va_list ap;
        va_start(ap, fmt);
        vfprintf(g_diagFile, fmt, ap);
        va_end(ap);
        fprintf(g_diagFile, "\n");
        fflush(g_diagFile);
    }
    LeaveCriticalSection(&g_diagCS);
}

static void FormatCaller(void* addr, char* out, size_t outCap) {
    if (!addr) {
        sprintf_s(out, outCap, "0x00000000");
        return;
    }
    HMODULE hm = nullptr;
    if (GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(addr), &hm) && hm) {
        char path[MAX_PATH] = {};
        if (GetModuleFileNameA(hm, path, MAX_PATH) > 0) {
            const char* base = strrchr(path, '\\');
            base = base ? (base + 1) : path;
            uintptr_t rva = reinterpret_cast<uintptr_t>(addr) - reinterpret_cast<uintptr_t>(hm);
            sprintf_s(out, outCap, "%s+0x%06X", base, static_cast<unsigned int>(rva));
            return;
        }
    }
    sprintf_s(out, outCap, "0x%p", addr);
}

static void* InstallStdApiHook(const char* dllName, const char* funcName, void* detourFunc) {
    HMODULE hm = GetModuleHandleA(dllName);
    if (!hm) return nullptr;
    uint8_t* target = reinterpret_cast<uint8_t*>(GetProcAddress(hm, funcName));
    if (!target) return nullptr;

    // Follow up to 2 indirect JMP stubs (FF 25 [ptr] or E9 rel32) used by Win11 forwarders
    for (int hop = 0; hop < 2; ++hop) {
        if (target[0] == 0xFF && target[1] == 0x25) {
            uint8_t** slot = *reinterpret_cast<uint8_t***>(target + 2);
            if (slot && *slot) target = *slot;
        } else if (target[0] == 0xE9) {
            int32_t rel = *reinterpret_cast<int32_t*>(target + 1);
            target = target + 5 + rel;
        } else {
            break;
        }
    }

    // Only patch standard 5-byte Win32 hotpatch prologue: 8B FF 55 8B EC
    if (!(target[0] == 0x8B && target[1] == 0xFF && target[2] == 0x55 && target[3] == 0x8B && target[4] == 0xEC)) {
        char loc[96];
        FormatCaller(target, loc, sizeof(loc));
        DiagLog("DIAG hook skip %s!%s (%s): bytes=%02X %02X %02X %02X %02X %02X",
                dllName, funcName, loc, target[0], target[1], target[2], target[3], target[4], target[5]);
        return nullptr;
    }

    if (!g_diagTrampPool) {
        g_diagTrampPool = reinterpret_cast<uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        g_diagTrampOff = 0;
    }
    if (!g_diagTrampPool || g_diagTrampOff + 16 > 4096) return nullptr;

    uint8_t* tramp = g_diagTrampPool + g_diagTrampOff;
    g_diagTrampOff += 16;

    std::memcpy(tramp, target, 5);
    tramp[5] = 0xE9;
    int32_t backRel = static_cast<int32_t>((target + 5) - (tramp + 10));
    std::memcpy(tramp + 6, &backRel, 4);

    DWORD oldProt = 0;
    if (!VirtualProtect(target, 5, PAGE_EXECUTE_READWRITE, &oldProt)) return nullptr;
    target[0] = 0xE9;
    int32_t fwdRel = static_cast<int32_t>(reinterpret_cast<uint8_t*>(detourFunc) - (target + 5));
    std::memcpy(target + 1, &fwdRel, 4);
    VirtualProtect(target, 5, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), target, 5);

    char loc[96];
    FormatCaller(target, loc, sizeof(loc));
    DiagLog("DIAG hooked %s!%s (%s)", dllName, funcName, loc);
    return tramp;
}

using ShowCursor_t          = int  (WINAPI*)(BOOL);
using MessageBeep_t         = BOOL (WINAPI*)(UINT);
using MessageBoxA_t         = int  (WINAPI*)(HWND, LPCSTR, LPCSTR, UINT);
using MessageBoxW_t         = int  (WINAPI*)(HWND, LPCWSTR, LPCWSTR, UINT);
using PlaySoundA_t          = BOOL (WINAPI*)(LPCSTR, HMODULE, DWORD);
using PlaySoundW_t          = BOOL (WINAPI*)(LPCWSTR, HMODULE, DWORD);
using CreateProcessA_t      = BOOL (WINAPI*)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
using CreateProcessW_t      = BOOL (WINAPI*)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
using PostQuitMessage_t     = void (WINAPI*)(int);
using ExitProcess_t         = void (WINAPI*)(UINT);
using SetForegroundWindow_t = BOOL (WINAPI*)(HWND);

static ShowCursor_t          g_origShowCursor          = nullptr;
static MessageBeep_t         g_origMessageBeep         = nullptr;
static MessageBoxA_t         g_origMessageBoxA         = nullptr;
static MessageBoxW_t         g_origMessageBoxW         = nullptr;
static PlaySoundA_t          g_origPlaySoundA          = nullptr;
static PlaySoundW_t          g_origPlaySoundW          = nullptr;
static CreateProcessA_t      g_origCreateProcessA      = nullptr;
static CreateProcessW_t      g_origCreateProcessW      = nullptr;
static PostQuitMessage_t     g_origPostQuitMessage     = nullptr;
static ExitProcess_t         g_origExitProcess         = nullptr;
static SetForegroundWindow_t g_origSetForegroundWindow = nullptr;

static int WINAPI Diag_ShowCursor(BOOL bShow) {
    int ret = g_origShowCursor(bShow);
    LONG n = InterlockedIncrement(&g_diagShowCurCnt);
    if (n <= 60 || (GetTickCount() - g_diagStartTick) < 25000) {
        char caller[96];
        FormatCaller(_ReturnAddress(), caller, sizeof(caller));
        DiagLog("ShowCursor(%d) -> %d  caller=%s", bShow ? 1 : 0, ret, caller);
    }
    return ret;
}

static BOOL WINAPI Diag_MessageBeep(UINT uType) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! MessageBeep(0x%08X)  caller=%s", uType, caller);
    return g_origMessageBeep(uType);
}

static int WINAPI Diag_MessageBoxA(HWND h, LPCSTR text, LPCSTR cap, UINT type) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! MessageBoxA(hwnd=%p, type=0x%X, cap=\"%.60s\", text=\"%.80s\") caller=%s",
            h, type, cap ? cap : "", text ? text : "", caller);
    return g_origMessageBoxA(h, text, cap, type);
}

static int WINAPI Diag_MessageBoxW(HWND h, LPCWSTR text, LPCWSTR cap, UINT type) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! MessageBoxW(hwnd=%p, type=0x%X, cap=\"%.60ls\", text=\"%.80ls\") caller=%s",
            h, type, cap ? cap : L"", text ? text : L"", caller);
    return g_origMessageBoxW(h, text, cap, type);
}

static BOOL WINAPI Diag_PlaySoundA(LPCSTR pszSound, HMODULE hmod, DWORD fdwSound) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! PlaySoundA(sound=%s, flags=0x%lX) caller=%s",
            (pszSound && reinterpret_cast<uintptr_t>(pszSound) > 0xFFFF) ? pszSound : "<atom/null>",
            fdwSound, caller);
    return g_origPlaySoundA(pszSound, hmod, fdwSound);
}

static BOOL WINAPI Diag_PlaySoundW(LPCWSTR pszSound, HMODULE hmod, DWORD fdwSound) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! PlaySoundW(sound=%ls, flags=0x%lX) caller=%s",
            (pszSound && reinterpret_cast<uintptr_t>(pszSound) > 0xFFFF) ? pszSound : L"<atom/null>",
            fdwSound, caller);
    return g_origPlaySoundW(pszSound, hmod, fdwSound);
}

static BOOL WINAPI Diag_CreateProcessA(
    LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta,
    BOOL inh, DWORD flags, LPVOID env, LPCSTR cwd, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! CreateProcessA(app=\"%.80s\", cmd=\"%.120s\") caller=%s",
            app ? app : "", cmd ? cmd : "", caller);
    return g_origCreateProcessA(app, cmd, pa, ta, inh, flags, env, cwd, si, pi);
}

static BOOL WINAPI Diag_CreateProcessW(
    LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta,
    BOOL inh, DWORD flags, LPVOID env, LPCWSTR cwd, LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("!!! CreateProcessW(app=\"%.80ls\", cmd=\"%.120ls\") caller=%s",
            app ? app : L"", cmd ? cmd : L"", caller);
    return g_origCreateProcessW(app, cmd, pa, ta, inh, flags, env, cwd, si, pi);
}

static void WINAPI Diag_PostQuitMessage(int code) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("PostQuitMessage(%d) caller=%s", code, caller);
    g_origPostQuitMessage(code);
}

static void WINAPI Diag_ExitProcess(UINT code) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    DiagLog("ExitProcess(%u) caller=%s", code, caller);
    g_origExitProcess(code);
}

static BOOL WINAPI Diag_SetForegroundWindow(HWND h) {
    char caller[96];
    FormatCaller(_ReturnAddress(), caller, sizeof(caller));
    char cls[48] = {};
    if (h) GetClassNameA(h, cls, sizeof(cls));
    DiagLog("SetForegroundWindow(hwnd=%p cls=\"%s\") caller=%s", h, cls, caller);
    return g_origSetForegroundWindow(h);
}

static LONG CALLBACK DiagVehHandler(PEXCEPTION_POINTERS ep) {
    if (!ep || !ep->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    // Skip harmless debug/thread-naming notifications
    if (code == 0x406D1388u || code == 0x40010006u || code == 0x4001000Au) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    LONG n = InterlockedIncrement(&g_diagVehCount);
    if (n <= 40) {
        char loc[96];
        FormatCaller(ep->ExceptionRecord->ExceptionAddress, loc, sizeof(loc));
        if (code == EXCEPTION_ACCESS_VIOLATION && ep->ExceptionRecord->NumberParameters >= 2) {
            DiagLog("!!! VEH #%ld: ACCESS_VIOLATION at %s (%s addr=0x%08lX)",
                    n, loc,
                    ep->ExceptionRecord->ExceptionInformation[0] ? "WRITE" : "READ",
                    static_cast<unsigned long>(ep->ExceptionRecord->ExceptionInformation[1]));
        } else {
            DiagLog("!!! VEH #%ld: code=0x%08lX flags=0x%lX at %s",
                    n, code, ep->ExceptionRecord->ExceptionFlags, loc);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void TryInstallLateDiagHooks() {
    if (!g_origPlaySoundA) g_origPlaySoundA = reinterpret_cast<PlaySoundA_t>(InstallStdApiHook("winmm.dll", "PlaySoundA", &Diag_PlaySoundA));
    if (!g_origPlaySoundW) g_origPlaySoundW = reinterpret_cast<PlaySoundW_t>(InstallStdApiHook("winmm.dll", "PlaySoundW", &Diag_PlaySoundW));
    if (!g_origPlaySoundA) g_origPlaySoundA = reinterpret_cast<PlaySoundA_t>(InstallStdApiHook("winmmbase.dll", "PlaySoundA", &Diag_PlaySoundA));
    if (!g_origPlaySoundW) g_origPlaySoundW = reinterpret_cast<PlaySoundW_t>(InstallStdApiHook("winmmbase.dll", "PlaySoundW", &Diag_PlaySoundW));
}

static DWORD WINAPI DiagMonitorThread(LPVOID) {
    bool dumpedRuntimeBytes = false;
    bool lateHooksTried = false;
    HWND lastHwnd = nullptr;
    HWND lastFg   = nullptr;
    uint8_t lastAct = 0xFF, lastFull = 0xFF, lastSysVis = 0xFF, lastCurScene = 0xFF;
    void* lastSurf = reinterpret_cast<void*>(1);
    void* lastNode = reinterpret_cast<void*>(1);
    DWORD lastPeriodic = 0;

    for (int iter = 0; iter < 600 && !g_diagStop; ++iter) {
        DWORD now = GetTickCount() - g_diagStartTick;
        HWND ghWnd = *reinterpret_cast<HWND*>(0x00659AD4);
        uint8_t act      = *reinterpret_cast<uint8_t*>(0x006F0A50);
        uint8_t run      = *reinterpret_cast<uint8_t*>(0x006F0A48);
        uint8_t ign      = *reinterpret_cast<uint8_t*>(0x006511AC);
        uint8_t resz     = *reinterpret_cast<uint8_t*>(0x006511BE);
        uint8_t full     = *reinterpret_cast<uint8_t*>(0x00604039);
        uint8_t curScene = *reinterpret_cast<uint8_t*>(0x00604060);
        void*   mSurf    = *reinterpret_cast<void**>(0x00659A90);
        void*   cNode    = *reinterpret_cast<void**>(0x00659A9C);
        uint8_t sysVis   = *reinterpret_cast<uint8_t*>(0x00659ACC);
        int32_t curX     = *reinterpret_cast<int32_t*>(0x00654ED8);
        int32_t curY     = *reinterpret_cast<int32_t*>(0x00654EDC);

        HWND fg = GetForegroundWindow();
        if (ghWnd && !lateHooksTried) {
            lateHooksTried = true;
            TryInstallLateDiagHooks();
        }
        if (ghWnd && !dumpedRuntimeBytes) {
            dumpedRuntimeBytes = true;
            auto dump8 = [](const char* label, uintptr_t addr) {
                const uint8_t* p = reinterpret_cast<const uint8_t*>(addr);
                DiagLog("MEM %s @ 0x%08X: %02X %02X %02X %02X %02X %02X %02X %02X",
                        label, addr, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
            };
            dump8("WndProc",          0x004011E0);
            dump8("MouseHandler",     0x00401C90);
            dump8("SyncSystemCursor", 0x00428420);
            dump8("SyncCur_Hide",     0x0042859B);
            dump8("SyncCur_Show",     0x004285B7);
            dump8("SGPExit",          0x004017F0);
            DiagLog("MODS: Wiz8.dll=%p srDD_OpenGLa=%p ddraw=%p Mss32=%p winmm=%p",
                    GetModuleHandleA("Wiz8.dll"),
                    GetModuleHandleA("srDD_OpenGLa.dll"),
                    GetModuleHandleA("ddraw.dll"),
                    GetModuleHandleA("Mss32.dll"),
                    GetModuleHandleA("winmm.dll"));
        }

        bool changed = (ghWnd != lastHwnd || fg != lastFg || act != lastAct ||
                        full != lastFull || sysVis != lastSysVis || curScene != lastCurScene ||
                        mSurf != lastSurf || cNode != lastNode);
        bool periodic = (now < 30000 && (now - lastPeriodic >= 1000));
        if (changed || periodic) {
            lastHwnd = ghWnd; lastFg = fg; lastAct = act; lastFull = full;
            lastSysVis = sysVis; lastCurScene = curScene; lastSurf = mSurf; lastNode = cNode;
            if (periodic) lastPeriodic = now;

            POINT pt = {};
            GetCursorPos(&pt);
            CURSORINFO ci = {};
            ci.cbSize = sizeof(ci);
            GetCursorInfo(&ci);

            RECT cr = {};
            if (ghWnd && IsWindow(ghWnd)) {
                GetClientRect(ghWnd, &cr);
                ClientToScreen(ghWnd, reinterpret_cast<LPPOINT>(&cr.left));
                ClientToScreen(ghWnd, reinterpret_cast<LPPOINT>(&cr.right));
            }
            char fgCls[48] = {}, fgTitle[48] = {};
            if (fg) {
                GetClassNameA(fg, fgCls, sizeof(fgCls));
                GetWindowTextA(fg, fgTitle, sizeof(fgTitle));
            }
            DiagLog("STATE hwnd=%p fg=%p(%s|%s) act=%u run=%u ign=%u resz=%u full=%u cScn=%u mSurf=%p cNode=%p sysVis=%u cur=(%d,%d) os=(%ld,%ld) ci=%lu cli=(%ld,%ld,%ld,%ld)",
                    ghWnd, fg, fgCls, fgTitle, act, run, ign, resz, full, curScene,
                    mSurf, cNode, sysVis, curX, curY, pt.x, pt.y, ci.flags,
                    cr.left, cr.top, cr.right, cr.bottom);
        }
        Sleep(now < 35000 ? 250 : 1000);
    }
    return 0;
}

static void* InstallExeDiagTrampoline(uintptr_t addr, const uint8_t* expected, size_t len, void* detour, const char* label) {
    uint8_t* target = reinterpret_cast<uint8_t*>(addr);
    if (std::memcmp(target, expected, len) != 0) {
        DiagLog("DIAG exe hook skip %s @ 0x%08X: signature mismatch", label, addr);
        return nullptr;
    }
    if (!g_diagTrampPool) {
        g_diagTrampPool = reinterpret_cast<uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        g_diagTrampOff = 0;
    }
    if (!g_diagTrampPool || g_diagTrampOff + 32 > 4096) return nullptr;
    uint8_t* tramp = g_diagTrampPool + g_diagTrampOff;
    g_diagTrampOff += 32;
    std::memcpy(tramp, target, len);
    tramp[len] = 0xE9;
    int32_t backRel = static_cast<int32_t>((target + len) - (tramp + len + 5));
    std::memcpy(tramp + len + 1, &backRel, 4);

    DWORD oldProt = 0;
    if (!VirtualProtect(target, len, PAGE_EXECUTE_READWRITE, &oldProt)) return nullptr;
    target[0] = 0xE9;
    int32_t fwdRel = static_cast<int32_t>(reinterpret_cast<uint8_t*>(detour) - (target + 5));
    std::memcpy(target + 1, &fwdRel, 4);
    for (size_t k = 5; k < len; ++k) target[k] = 0x90;
    VirtualProtect(target, len, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), target, len);
    FlushInstructionCache(GetCurrentProcess(), tramp, len + 5);
    DiagLog("DIAG exe hooked %s @ 0x%08X -> %p", label, addr, detour);
    return tramp;
}

using KeyDownUp_t       = void (__cdecl*)(uint32_t, uint32_t, uint8_t);
using RenderFrameImpl_t = void (__cdecl*)();
static KeyDownUp_t       g_origDiagKeyDownUp       = nullptr;
static RenderFrameImpl_t g_origDiagRenderFrameImpl = nullptr;
static LONGLONG          g_diagLastKeyDownQpc      = 0;
static uint32_t          g_diagLastKeyVk           = 0;
static uint32_t          g_diagKeyRepeatCount      = 0;
static LONGLONG          g_diagPrevFrameEndQpc     = 0;
static LONGLONG          g_diagPerfWindowStartQpc  = 0;
static uint32_t          g_diagPerfFrames          = 0;
static double            g_diagPerfMaxGapMs        = 0.0;
static double            g_diagPerfMaxRenderMs     = 0.0;

static void __cdecl Diag_KeyDownUp(uint32_t vk, uint32_t lParam, uint8_t isDown) {
    LARGE_INTEGER t0 = {}, t1 = {};
    QueryPerformanceCounter(&t0);
    if (isDown) {
        if (g_diagLastKeyDownQpc == 0) {
            g_diagLastKeyDownQpc = t0.QuadPart;
            g_diagLastKeyVk      = vk;
            g_diagKeyRepeatCount = 0;
        } else {
            ++g_diagKeyRepeatCount;
        }
    }
    g_origDiagKeyDownUp(vk, lParam, isDown);
    QueryPerformanceCounter(&t1);
    double ms = DiagQpcToMs(t1.QuadPart - t0.QuadPart);
    if (ms >= 5.0) {
        DiagLog("KEY_SLOW vk=0x%02X down=%u dt=%.2fms", vk, isDown, ms);
    }
}

static void __cdecl Diag_RenderFrameImpl() {
    LARGE_INTEGER t0 = {}, t1 = {};
    QueryPerformanceCounter(&t0);
    double gapMs = 0.0;
    if (g_diagPrevFrameEndQpc != 0) {
        gapMs = DiagQpcToMs(t0.QuadPart - g_diagPrevFrameEndQpc);
        if (gapMs > g_diagPerfMaxGapMs) g_diagPerfMaxGapMs = gapMs;
        if (gapMs >= 80.0) {
            DiagLog("HITCH_GAP gap=%.1fms (between frames)", gapMs);
        }
    }

    g_origDiagRenderFrameImpl();

    QueryPerformanceCounter(&t1);
    double renderMs = DiagQpcToMs(t1.QuadPart - t0.QuadPart);
    g_diagPrevFrameEndQpc = t1.QuadPart;
    ++g_diagPerfFrames;
    if (renderMs > g_diagPerfMaxRenderMs) g_diagPerfMaxRenderMs = renderMs;
    if (renderMs >= 50.0) {
        DiagLog("HITCH_RENDER dt=%.1fms", renderMs);
    }

    if (g_diagLastKeyDownQpc != 0) {
        double keyMs = DiagQpcToMs(t1.QuadPart - g_diagLastKeyDownQpc);
        if (keyMs >= 50.0) {
            DiagLog("KEY_LAG vk=0x%02X keyToFrame=%.1fms gap=%.1fms render=%.1fms repeats=%u",
                    g_diagLastKeyVk, keyMs, gapMs, renderMs, g_diagKeyRepeatCount);
        }
        g_diagLastKeyDownQpc = 0;
        g_diagKeyRepeatCount = 0;
    }

    if (g_diagPerfWindowStartQpc == 0) {
        g_diagPerfWindowStartQpc = t1.QuadPart;
    } else {
        double winMs = DiagQpcToMs(t1.QuadPart - g_diagPerfWindowStartQpc);
        if (winMs >= 5000.0) {
            double fps = (g_diagPerfFrames * 1000.0) / winMs;
            LONG gdiCnt  = InterlockedExchange(&g_diagGdiCount, 0);
            LONG fontCnt = InterlockedExchange(&g_diagFontCalls, 0);
            DiagLog("PERF 5s: fps=%.1f maxGap=%.1fms maxRender=%.1fms gdi=%ld(max=%.2fms) font=%ld(max=%.2fms)",
                    fps, g_diagPerfMaxGapMs, g_diagPerfMaxRenderMs,
                    gdiCnt, g_diagGdiMaxMs, fontCnt, g_diagFontMaxMs);
            g_diagPerfWindowStartQpc = t1.QuadPart;
            g_diagPerfFrames         = 0;
            g_diagPerfMaxGapMs       = 0.0;
            g_diagPerfMaxRenderMs    = 0.0;
            g_diagGdiMaxMs           = 0.0;
            g_diagFontMaxMs          = 0.0;
        }
    }
}

static void StartDiagTrace() {
    if (!g_diagTrace) return;
    QueryPerformanceFrequency(&g_diagQpcFreq);
    InitializeCriticalSection(&g_diagCS);
    g_diagCSInit = true;
    g_diagStartTick = GetTickCount();
    DiagLog("=== DiagTrace started (PID=%lu, ver=%ls) ===", GetCurrentProcessId(), kPatchVersionNum);

    g_diagVehHandle = AddVectoredExceptionHandler(1, DiagVehHandler);

    g_origShowCursor          = reinterpret_cast<ShowCursor_t>(InstallStdApiHook("user32.dll", "ShowCursor", &Diag_ShowCursor));
    g_origMessageBeep         = reinterpret_cast<MessageBeep_t>(InstallStdApiHook("user32.dll", "MessageBeep", &Diag_MessageBeep));
    g_origMessageBoxA         = reinterpret_cast<MessageBoxA_t>(InstallStdApiHook("user32.dll", "MessageBoxA", &Diag_MessageBoxA));
    g_origMessageBoxW         = reinterpret_cast<MessageBoxW_t>(InstallStdApiHook("user32.dll", "MessageBoxW", &Diag_MessageBoxW));
    g_origSetForegroundWindow = reinterpret_cast<SetForegroundWindow_t>(InstallStdApiHook("user32.dll", "SetForegroundWindow", &Diag_SetForegroundWindow));
    g_origPostQuitMessage     = reinterpret_cast<PostQuitMessage_t>(InstallStdApiHook("user32.dll", "PostQuitMessage", &Diag_PostQuitMessage));
    g_origCreateProcessA      = reinterpret_cast<CreateProcessA_t>(InstallStdApiHook("kernel32.dll", "CreateProcessA", &Diag_CreateProcessA));
    g_origCreateProcessW      = reinterpret_cast<CreateProcessW_t>(InstallStdApiHook("kernel32.dll", "CreateProcessW", &Diag_CreateProcessW));
    g_origExitProcess         = reinterpret_cast<ExitProcess_t>(InstallStdApiHook("kernel32.dll", "ExitProcess", &Diag_ExitProcess));
    TryInstallLateDiagHooks();

    static const uint8_t kKeyDownUpSig[5]       = { 0x83, 0xEC, 0x08, 0x53, 0x56 };
    static const uint8_t kRenderFrameImplSig[7] = { 0x83, 0xEC, 0x3C, 0x8D, 0x4C, 0x24, 0x10 };
    g_origDiagKeyDownUp = reinterpret_cast<KeyDownUp_t>(
        InstallExeDiagTrampoline(0x00402290, kKeyDownUpSig, sizeof(kKeyDownUpSig), &Diag_KeyDownUp, "KeyDownUp"));
    g_origDiagRenderFrameImpl = reinterpret_cast<RenderFrameImpl_t>(
        InstallExeDiagTrampoline(0x00426870, kRenderFrameImplSig, sizeof(kRenderFrameImplSig), &Diag_RenderFrameImpl, "RenderFrameImpl"));

    HANDLE hTh = CreateThread(nullptr, 0, DiagMonitorThread, nullptr, 0, nullptr);
    if (hTh) CloseHandle(hTh);
}

#ifdef WIZ8_TARGET_VANILLA124
// Deferred 1-shot hook on InitializeFontManager (0x00407D30) so our font/CJK
// hooks install AFTER wiz8-widescreen's version.dll runs HybridInstall() in WinMain.
static uint8_t g_origInitFontMgrBytes[5] = {};
static bool    g_deferredHooksInstalled  = false;

using InitFontMgr_t = uint8_t (__cdecl*)(uint16_t, FontTranslationTable*);

static uint8_t __cdecl Hook_InitializeFontManager_Bootstrap(
    uint16_t usDefaultPixelDepth, FontTranslationTable* pTransTable)
{
    DWORD oldProt = 0;
    if (VirtualProtect(reinterpret_cast<void*>(ADDR_InitializeFontManager), 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
        std::memcpy(reinterpret_cast<void*>(ADDR_InitializeFontManager), g_origInitFontMgrBytes, 5);
        VirtualProtect(reinterpret_cast<void*>(ADDR_InitializeFontManager), 5, oldProt, &oldProt);
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(ADDR_InitializeFontManager), 5);
    }
    if (!g_deferredHooksInstalled) {
        g_deferredHooksInstalled = true;
        LogMsg("InitializeFontManager reached (post-HybridInstall); installing CJK hooks...");
        InstallFontHooks();
    }
    return reinterpret_cast<InitFontMgr_t>(ADDR_InitializeFontManager)(usDefaultPixelDepth, pTransTable);
}

static void InstallDeferredVanillaBootstrap() {
    const uint8_t* sig = reinterpret_cast<const uint8_t*>(ADDR_InitializeFontManager);
    if (sig[0] != 0x83 || sig[1] != 0xEC || sig[2] != 0x0C || sig[3] != 0x8D) {
        LogMsg("WARNING: Wiz8.exe 1.2.4 InitializeFontManager signature mismatch at 0x%08X (%02X %02X %02X %02X); skipping hooks.",
               ADDR_InitializeFontManager, sig[0], sig[1], sig[2], sig[3]);
        return;
    }
    std::memcpy(g_origInitFontMgrBytes, sig, 5);
    WriteJmpHook(ADDR_InitializeFontManager, &Hook_InitializeFontManager_Bootstrap, "InitializeFontManager(bootstrap)");
}
#else
// ---------------------------------------------------------------------------
// cfagent1.28.dll Proxy Forwarding
// ---------------------------------------------------------------------------
static HMODULE g_origCFAgent = nullptr;
using DummyExport_t = int (__cdecl*)();

__declspec(dllexport) int __cdecl ExportedFunctionToGenerateLibFile() {
    if (g_origCFAgent) {
        auto fn = reinterpret_cast<DummyExport_t>(
            GetProcAddress(g_origCFAgent, "?ExportedFunctionToGenerateLibFile@@YAHXZ"));
        if (fn) return fn();
    }
    return 0;
}
#endif

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID lpvReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinst);
#ifdef WIZ8_TARGET_VANILLA124
        if (!InitWinmmProxy()) {
            return FALSE;
        }
#endif
        InitializeCriticalSection(&g_cacheCS);
        InitializeCriticalSection(&g_kwCS);
        LoadConfig(hinst);
#ifdef WIZ8_TARGET_VANILLA124
        LogMsg("=== wiz8_zh_tw (winmm.dll proxy for vanilla 1.2.4 / wiz8-widescreen) attached ===");
        LoadKeywordDisplayMap(hinst);
        InstallDeferredVanillaBootstrap();
#else
        LogMsg("=== wiz8_zh_tw.dll attached ===");
        LoadKeywordDisplayMap(hinst);

        // Chain-load original cfagent1.28_orig.dll so Cosmic Forge Agent keeps working
        g_origCFAgent = LoadLibraryA("cfagent1.28_orig.dll");
        LogMsg("Loaded cfagent1.28_orig.dll: %p", g_origCFAgent);

        InstallFontHooks();
        StartDiagTrace();
#endif
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_diagTrace) {
            InterlockedExchange(&g_diagStop, 1);
            DiagLog("=== DLL_PROCESS_DETACH lpvReserved=%p ===", lpvReserved);
            if (g_diagFile) {
                fclose(g_diagFile);
                g_diagFile = nullptr;
            }
        }
        if (g_logFile) {
            fclose(g_logFile);
            g_logFile = nullptr;
        }
        // Only tear down CS / private fonts on explicit FreeLibrary; during process exit
        // (lpvReserved != NULL) OS reclaims all resources safely without teardown races.
        if (!lpvReserved) {
            if (g_hPrivateFontJournal && g_hPrivateFontJournal != g_hPrivateFontMain) {
                RemoveFontMemResourceEx(g_hPrivateFontJournal);
            }
            if (g_hPrivateFontMain) {
                RemoveFontMemResourceEx(g_hPrivateFontMain);
            }
            DeleteCriticalSection(&g_kwCS);
            DeleteCriticalSection(&g_cacheCS);
        }
    }
    return TRUE;
}
