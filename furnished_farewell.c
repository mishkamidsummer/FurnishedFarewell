/*
 * MishkaMidsummer Furnished Farewell 0.7.1.
 * Profile: UC 1.17.0.66 or EA/Origin 1.18.0.189, chosen at build time.
 * Native addresses are RVAs relative to the actual loaded image.
 * MinHook 1.3.4 is bundled under its BSD license.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "MinHook.h"
#include "notices.h"

#define VERSION "0.7.1"
#ifdef FF_EA
#define EDITION "EA/Origin Legacy"
#define IMAGE_TIMESTAMP 0x67f41f02u
#define IMAGE_SIZE 0x01417000u
#define CLEANUP_RVA 0xddd5dau
#define STAY_RVA 0x533d7eu
#define FLAGS_RVA 0x4c9ec0u
#define PAYOUT_RVA 0xdd1c3au
#define LOT_DATA_TABLE_RVA 0xf7bb48u
#define STAY_CALLER_RVA 0xddd814u
#define VALUE_CALLER_RVA 0x474eebu
#define STAY_MASK 0x0010u
#define RETENTION_RVA 0xddd837u
#define RETENTION_SKIP 0xddd8d6u
#define VAR_START 0xa6u
#define LOT_FLAGS 0x60u
#define LOT_OFFSET 0x1cu
#define VAR_GETTER 0x52fb30u
#define VAR_BYTES "\x66\x8b\x44\x24\x04\x66\x83\xf8"
#else
#define EDITION "UC"
#define RETENTION_SKIP 0xafbf04u
#define VAR_START 0x9au
#define LOT_FLAGS 0x48u
#define LOT_OFFSET 0x20u
#define VAR_GETTER 0x4c9750u
#define VAR_BYTES "\x66\x8b\x44\x24\x04\x66\x85\xc0"
#define IMAGE_TIMESTAMP 0x48f12b6fu
#define IMAGE_SIZE 0x02c114e0u
#define CLEANUP_RVA 0x00afbc41u
#define STAY_RVA 0x004c8b06u
#define FLAGS_RVA 0x0041e450u
#define PAYOUT_RVA 0x00aeacc2u
#define LOT_DATA_TABLE_RVA 0x00e1ff98u
#define STAY_CALLER_RVA 0x00afbe5cu
#define VALUE_CALLER_RVA 0x00448448u
#define STAY_MASK 0x0010u
#define RETENTION_RVA 0x00afbe7eu
#endif
#include "retained_guids.h"

typedef struct CpuContext {
    uint32_t edi, esi, ebp, saved_esp, ebx, edx, ecx, eax;
} CpuContext;

typedef struct CleanupScope {
    uintptr_t lot, data;
    LONG changed;
    unsigned keep;
} CleanupScope;

typedef void (__attribute__((thiscall)) *CleanupFunction)(void *);
typedef uintptr_t (__attribute__((thiscall)) *PointerGetter)(void *);
typedef uint32_t (__attribute__((thiscall)) *FlagsFunction)(void *, uint32_t);

void *g_stay_trampoline, *g_payout_trampoline;
void *g_flags_trampoline;
void *g_retention_trampoline;
uintptr_t g_retention_skip;
uintptr_t g_stay_resume, g_stay_caller, g_value_caller;
CleanupFunction g_cleanup_original;
DWORD g_scope_tls = TLS_OUT_OF_INDEXES;
static uintptr_t g_image;
static DWORD g_image_size;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static volatile LONG g_log_busy, g_value_events, g_payout_events;
/* False until every hook is installed. Failed installation leaves all
 * surviving detours as native pass-throughs, never half a furniture mod. */
static volatile LONG g_ready;

static BOOL peek(uintptr_t p, void *out, SIZE_T size) {
    SIZE_T copied = 0;
    return p && ReadProcessMemory(GetCurrentProcess(), (void *)p, out,
                                  size, &copied) && copied == size;
}

static uint32_t read32(uintptr_t p) {
    uint32_t value = 0;
    peek(p, &value, sizeof(value));
    return value;
}

static BOOL in_image(uintptr_t p) {
    return p >= g_image && p - g_image < g_image_size;
}

/* An unknown interface or lot type keeps the native behavior. */
static BOOL normal_lot_data(uintptr_t data) {
    return data && read32(data) == g_image + LOT_DATA_TABLE_RVA &&
           read32(data + 0x18) == 0;
}

static void __attribute__((noinline)) log_line(const char *format, ...) {
    char line[1400];
    va_list ap;
    DWORD written;
    int n;
    if (g_log == INVALID_HANDLE_VALUE ||
        InterlockedCompareExchange(&g_log_busy, 1, 0)) return;
    va_start(ap, format);
    n = vsnprintf(line, sizeof(line) - 3, format, ap);
    va_end(ap);
    if (n >= 0) {
        if (n > (int)sizeof(line) - 3) n = (int)sizeof(line) - 3;
        line[n++] = '\r'; line[n++] = '\n';
        WriteFile(g_log, line, (DWORD)n, &written, NULL);
    }
    InterlockedExchange(&g_log_busy, 0);
}

#include "moveout_dialog.h"
#include "lot_choice.h"

/* Derive LotData only by interpreting a verified, side-effect-free getter.
 * Either choice enables architecture retention during residential eviction.
 * A verified KEEP choice also enables ordinary furniture retention.
 */
void __attribute__((fastcall, noinline, used))
hook_cleanup(void *state, void *unused_edx) {
    DWORD entering_error = GetLastError(), leaving_error;
    void *previous = TlsGetValue(g_scope_tls);
    CleanupScope scope = {0};
    uint32_t data = 0;
    BOOL active = FALSE, keyed = FALSE;
    unsigned decision;
    (void)unused_edx;
    if (!g_ready) {
        SetLastError(entering_error);
        g_cleanup_original(state);
        return;
    }
    scope.lot = read32((uintptr_t)state + LOT_OFFSET);
    if (ff_pure_getter(scope.lot, 0x10, &data)) {
        scope.data = data;
        active = normal_lot_data(scope.data) &&
                 (read32(scope.data + LOT_FLAGS) & 8u);
    }
    if (active) {
        decision = ff_decision_for_lot(scope.lot, NULL, &keyed);
        scope.keep = keyed && decision == FF_KEEP;
    }
    /* Clear an outer active scope while processing an excluded nested lot. */
    if (!TlsSetValue(g_scope_tls, active ? &scope : NULL)) active = FALSE;
    if (active)
        log_line("CLEANUP BEGIN lot=%08lx data=%08lx flags=%08lx type=0 keep=%u",
                 (unsigned long)scope.lot, (unsigned long)scope.data,
                 (unsigned long)read32(scope.data + LOT_FLAGS), scope.keep);
    SetLastError(entering_error);
    g_cleanup_original(state);
    leaving_error = GetLastError();
    TlsSetValue(g_scope_tls, previous);
    if (active) {
        log_line("CLEANUP END lot=%08lx stay_decisions=%ld",
                 (unsigned long)scope.lot, scope.changed);
        if (g_log!=INVALID_HANDLE_VALUE) FlushFileBuffers(g_log);
    }
    SetLastError(leaving_error);
}

/* Intercept only the native decision reached after type-2 objects and the
 * native category exemption have already taken their original branches.
 * EBP still belongs to the cleanup caller. Its special-object exclusions
 * remain effective. Only the loaded value of AX changes; object data does not.
 */
void __attribute__((cdecl, noinline, used)) apply_stay(CpuContext *ctx) {
    DWORD last_error = GetLastError();
    CleanupScope *scope = g_ready ? TlsGetValue(g_scope_tls) : NULL;
    uint16_t flags = 0;
    unsigned char forced_cleanup = 1;
    #ifdef FF_EA
    BYTE exception=1;
    peek(ctx->esi + 0xfc, &flags, sizeof(flags));
    if (g_ready && scope && scope->keep &&
        peek(ctx->ebp - 0x11,&exception,1) && !exception &&
        peek(ctx->ebp - 0x15,&forced_cleanup,1) && !forced_cleanup) {
#else
    peek(ctx->esi + 0xf0, &flags, sizeof(flags));
    if (g_ready && scope && scope->keep && !(ctx->ebx & 0xffu) &&
        peek(ctx->ebp - 0xe, &forced_cleanup, 1) && !forced_cleanup) {
        #endif
        if (!(flags & STAY_MASK)) {
            ++scope->changed;
            if (scope->changed <= 20) {
                uint16_t id = 0;
                peek(ctx->esi + VAR_START + 0x126, &id, sizeof(id));
                log_line("STAY object=%08lx id=%u flags=%04x",
                         (unsigned long)ctx->esi, id, flags);
            }
        }
        flags |= STAY_MASK;
    }
#ifdef FF_EA
    ctx->eax = flags; /* EA displaced movzx eax,word ptr [esi+fc]. */
#else
    /* Emulate the displaced mov ax,[esi+f0h], preserving upper EAX. */
    ctx->eax = (ctx->eax & 0xffff0000u) | flags;
#endif
    SetLastError(last_error);
}

/* For this exact native caller EDI is the lot description. Obtain its stable
 * neighborhood/lot key instead of persisting process addresses. All other
 * callers execute the original flag predicate through its trampoline.
 */
void __attribute__((cdecl, noinline, used)) prepare_value(CpuContext *ctx) {
    DWORD last_error = GetLastError();
    uint32_t flags = read32(ctx->ecx + LOT_FLAGS);
    BOOL keyed;
    unsigned decision = FF_KEEP;
    if (g_ready && (flags & 8u) && normal_lot_data(ctx->ecx)) {
#ifdef FF_EA
        decision=ff_decision_for_provider(ctx->ebx,read32(ctx->ebp-0x24),NULL,&keyed);
#else
        /* The native valuation saves its owning quote provider at caller
         * ESP+24h. At the flag-method entry the return and mask occupy 8
         * bytes: saved_esp+4+2ch reconstructs that same provider slot.
         */
        decision = ff_decision_for_provider(ctx->edi,
                     read32(ctx->saved_esp + 0x30u), NULL, &keyed);
#endif
        if (keyed && decision == FF_KEEP) {
            LONG event = InterlockedIncrement(&g_value_events);
            if (event <= 80)
                log_line("FURNISHED VALUE #%ld data=%08lx native_mark8=%lu exposed_mark8=0",
                         event, (unsigned long)ctx->ecx, 1ul);
            flags &= ~8u;
        }
    }
    ctx->eax = flags;
    SetLastError(last_error);
}

/* Observer only: the original payout has already run at this address. */
void __attribute__((cdecl, noinline, used)) trace_payout(CpuContext *ctx) {
    DWORD last_error = GetLastError();
    if (!g_ready) { SetLastError(last_error); return; }
    LONG event = InterlockedIncrement(&g_payout_events);
    if (event <= 100) {
#ifdef FF_EA
        log_line("PAYOUT applied, lot=%08lx", (unsigned long)ctx->edi);
#else
        log_line("PAYOUT #%ld lot_id=%ld type=%ld quote=%ld funds_after=%ld family=%08lx",
                 event, (long)(int32_t)read32(ctx->ebp - 8),
                 (long)(int32_t)read32(ctx->ebp - 4),
                 (long)(int32_t)read32(ctx->ebp - 0x10),
                 (long)(int32_t)read32(ctx->edi + 0x54),
                 (unsigned long)ctx->edi);
#endif
        if (g_log!=INVALID_HANDLE_VALUE) FlushFileBuffers(g_log);
    }
    if (normal_lot_data(ctx->eax)) {
        LotKey key;
#ifdef FF_EA
        if (ff_lot_key_from_provider(ctx->edi,ctx->ebp,&key)) {
#else
        if (ff_lot_key_from_provider(ctx->esi, read32(ctx->ebp + 0xcu), &key)) {
#endif
            unsigned choice = (unsigned)ff_show_choice();
            BOOL written;
            /* The native transaction has already paid funds here. One caller
             * ignores its boolean return, so pretending to cancel move-out at
             * this point would not be a safe rollback. Commit and read back,
             * or explicitly accept the named stored mode in the error dialog. */
            while (!(written = ff_write_decision(&key, choice))) {
                unsigned stored = ff_read_decision(&key);
                int response = ff_retry_choice_save(stored);
                if (response != IDRETRY) {
                    if (response != IDCANCEL)
                        log_line("CHOICE SAVE ERROR: warning unavailable; using stored fallback.");
                    break;
                }
            }
            if (!written) choice = ff_read_decision(&key);
            log_line("MOVEOUT CHOICE hood=%08lx lot=%lu mode=%s persisted=%u",
                     (unsigned long)key.hood, (unsigned long)key.lot,
                     choice == FF_REMOVE ? "REMOVE" : "KEEP", written != 0);
        } else log_line("MOVEOUT CHOICE SKIPPED: stable lot key unavailable.");
    }
    SetLastError(last_error);
}

static BOOL ff_guid_in_list(uint32_t guid, const uint32_t *guids, size_t count) {
    size_t lo = 0, hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (guids[mid] == guid) return TRUE;
        if (guids[mid] < guid) lo = mid + 1;
        else hi = mid;
    }
    return FALSE;
}

/* The original code has just obtained the definition GUID. The fixed UC lists
 * cover columns, diagonal window tiles and original vehicles. Verified object
 * variable 3b also recognizes columns (8), windows (22), and ownable cars (103).
 * Init paths: ConnectedColumnGlobals 7f8ec725:2006, WindowGlobals
 * 7ff616d0:2000 (also called by diagonal Init 2006), Ownable 7f4ea230:2071.
 * These set BCON0106 entries 8,22,103, respectively. This covers an unknown
 * CC GUID when it uses the same native category. The window rule deliberately
 * covers the common category, including both straight and diagonal instances.
 * During recognized residential eviction, architecture is exempt regardless
 * of furniture choice. The vehicle exception requires KEEP.
 */
void __attribute__((cdecl, noinline, used)) prepare_retention(CpuContext *ctx) {
    DWORD last_error = GetLastError();
    CleanupScope *scope = g_ready ? TlsGetValue(g_scope_tls) : NULL;
    uint32_t guid = ctx->eax;
    int16_t location;
    uintptr_t table;
    uint16_t category = 0;
    BOOL category_known, listed_architecture, listed_vehicle, ownable, architecture;
    ctx->eax = 0;
    if (!scope) goto done;

    /* Match the original generic object-variable getter before interpreting
     * variable 0x1d at its verified offset. The original LotCleaner treats a
     * negative value here as off-world. Never retain off-world instances.
     */
#ifdef FF_EA
    uintptr_t object=ctx->ebx;
#else
    uintptr_t object=ctx->esi;
#endif
    table = read32(object);
    if (!in_image(table) || read32(table + 0x34) != g_image + VAR_GETTER ||
        !ff_bytes(g_image + VAR_GETTER,
                  (const unsigned char *)VAR_BYTES, 8) ||
        !peek(object + VAR_START + 0x1du*2u, &location, sizeof(location)) ||
        location < 0) goto done;

    category_known = peek(object + VAR_START + 0x3bu*2u, &category, sizeof(category));
    listed_architecture = ff_guid_in_list(guid, ff_architecture_guids,
        sizeof(ff_architecture_guids) / sizeof(ff_architecture_guids[0]));
    architecture = listed_architecture || (category_known && (category == 8u || category == 22u));
    ownable = scope->keep && category_known && category == 0x67u;
    listed_vehicle = scope->keep && ff_guid_in_list(guid, ff_vehicle_guids,
        sizeof(ff_vehicle_guids) / sizeof(ff_vehicle_guids[0]));
    if (!architecture && !ownable && !listed_vehicle) goto done;

    ctx->eax = 1;
    /* Count every decision but limit per-object log messages. */
    if (++scope->changed > 60) goto done;
    if (architecture) {
        log_line("ARCHITECTURE RETAIN guid=%08lx object=%08lx listed=%u category=%u keep=%u",
                 (unsigned long)guid, (unsigned long)object,
                 listed_architecture != 0, category_known ? category : 0, scope->keep);
    } else if (ownable) {
        uint16_t state = 0;
        BOOL state_known = peek(object + VAR_START + 0x0cu*2u, &state, sizeof(state));
        log_line("OWNABLE CAR RETAIN guid=%08lx object=%08lx listed=%u category=0067 state_known=%u state=%u",
                 (unsigned long)guid, (unsigned long)object, listed_vehicle != 0,
                 state_known != 0, state);
    } else log_line("SPECIAL RETAIN guid=%08lx object=%08lx", (unsigned long)guid,
                    (unsigned long)object);
done:
    SetLastError(last_error);
}

/* Preserve general registers, flags, x87 and SSE around C observers. */
#define SAVE_AND_CALL(name) \
    "pushad\n" \
    "cld\n" \
    "mov ebp, esp\n" \
    "sub esp, 528\n" \
    "and esp, -16\n" \
    "fxsave [esp]\n" \
    "sub esp, 12\n" \
    "push ebp\n" \
    "call _" name "\n" \
    "add esp, 16\n" \
    "fxrstor [esp]\n" \
    "mov esp, ebp\n" \
    "popad\n"

void __attribute__((naked, noinline, used, no_stack_protector)) hook_retention(void) {
    __asm__("pushfd\n"
            "push eax\n"
            SAVE_AND_CALL("prepare_retention")
            "test eax, eax\n"
            "jnz 1f\n"
            "pop eax\n"
            "popfd\n"
            "jmp DWORD PTR [_g_retention_trampoline]\n"
            "1: pop eax\n"
            "popfd\n"
            "jmp DWORD PTR [_g_retention_skip]\n");
}

void __attribute__((naked, noinline, used, no_stack_protector)) hook_stay(void) {
    __asm__("pushfd\n"
            /* One saved ESI and the pushed flags precede the native return. */
            "push eax\n"
            "mov eax, DWORD PTR [_g_stay_caller]\n"
            "cmp DWORD PTR [esp + 12], eax\n"
            "pop eax\n"
            "jne 1f\n"
            SAVE_AND_CALL("apply_stay")
            "popfd\n"
            "jmp DWORD PTR [_g_stay_resume]\n"
            "1: popfd\n"
            "jmp DWORD PTR [_g_stay_trampoline]\n");
}

void __attribute__((naked, noinline, used, no_stack_protector)) hook_payout(void) {
    __asm__("pushfd\n"
            SAVE_AND_CALL("trace_payout")
            "popfd\n"
            "jmp DWORD PTR [_g_payout_trampoline]\n");
}

void __attribute__((naked, noinline, used, no_stack_protector)) hook_flags(void) {
    __asm__("pushfd\n"
            "cmp DWORD PTR [esp + 8], 8\n"
            "jne 1f\n"
            "push eax\n"
            "mov eax, DWORD PTR [_g_value_caller]\n"
            "cmp DWORD PTR [esp + 8], eax\n"
            "pop eax\n"
            "jne 1f\n"
            SAVE_AND_CALL("prepare_value")
            "popfd\n"
#ifdef FF_EA
            "mov ecx, eax\n"
            "and ecx, DWORD PTR [esp+4]\n"
            "cmp ecx, DWORD PTR [esp+4]\n"
            "sete al\n"
            "ret 4\n"
#else
            /* Exact original predicate arithmetic, operating on the loaded
             * flags value prepared above. Same volatile ECX and ret 4 ABI. */
            "mov ecx, 8\n"
            "and eax, ecx\n"
            "sub eax, ecx\n"
            "neg eax\n"
            "sbb eax, eax\n"
            "inc eax\n"
            "ret 4\n"
#endif
            "1: popfd\n"
            "jmp DWORD PTR [_g_flags_trampoline]\n");
}


typedef struct HookSpec {
    uint32_t rva;
    const unsigned char *signature;
    SIZE_T length;
    void *replacement;
    void **original;
} HookSpec;

static BOOL supported_image(void) {
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    g_image = (uintptr_t)GetModuleHandleW(NULL);
    if (!peek(g_image, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew <= 0 || dos.e_lfanew > 0x100000 ||
        !peek(g_image + dos.e_lfanew, &nt, sizeof(nt)) ||
        nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return FALSE;
    g_image_size = nt.OptionalHeader.SizeOfImage;
    log_line("image base=%08lx size=%08lx timestamp=%08lx flags=%04x",
             (unsigned long)g_image, (unsigned long)g_image_size,
             (unsigned long)nt.FileHeader.TimeDateStamp,
             nt.FileHeader.Characteristics);
    if (g_image_size != IMAGE_SIZE || nt.FileHeader.TimeDateStamp != IMAGE_TIMESTAMP)
        return FALSE;
    return TRUE;
}

static BOOL open_log(void) {
    wchar_t directory[MAX_PATH], path[MAX_PATH];
#ifdef FF_EA
    static const wchar_t name[] = L"MishkaMidsummer_FurnishedFarewell_EA_Legacy.log";
    static const wchar_t choice_name[] = L"MishkaMidsummer_FurnishedFarewell_EA_Legacy_FurnitureChoice.ini";
#else
    static const wchar_t name[] = L"MishkaMidsummer_FurnishedFarewell_UC.log";
    static const wchar_t choice_name[] = L"MishkaMidsummer_FurnishedFarewell_FurnitureChoice.ini";
#endif
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_PERSONAL,NULL,SHGFP_TYPE_CURRENT,directory)) ||
        wcslen(directory)+wcslen(choice_name)+2>=MAX_PATH) return FALSE;
    swprintf(g_choice_path,MAX_PATH,L"%ls\\%ls",directory,choice_name);
    if (SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,SHGFP_TYPE_CURRENT,directory)) &&
        wcslen(directory)+wcslen(name)+2<MAX_PATH) {
        swprintf(path,MAX_PATH,L"%ls\\%ls",directory,name);
        g_log=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    }
    return TRUE;
}

static DWORD WINAPI initialize_mod(void *unused) {
#ifdef FF_EA
    unsigned char cleanup_sig[] = {0xb8,0x83,0x5d,0x74,0xa0,0xe8,0x50,0x1b,0xbe,0xff,0x83,0xec,0x38,0x57,0x8b,0xf9,0x89,0x7d,0xec,0x8b,0x4f,0x1c,0x8b,0x01,0xff};
    static const unsigned char stay_sig[] = {0x0f,0xb7,0x86,0xfc,0x00,0x00,0x00,0x8b,0xc8,0x83,0xe1,0x10,0xa8,0x08,0x74};
    static const unsigned char flags_sig[] = {0x8b,0x49,0x60,0x23,0x4c,0x24,0x04,0x3b,0x4c,0x24,0x04,0x0f,0x94,0xc0,0xc2,0x04,0x00};
    static const unsigned char payout_sig[] = {0x6a,0x08,0x8b,0xc8,0x8b,0x10,0xff,0x52,0x58,0x8b,0x07,0x8b,0xcf,0x6a,0x00};
    static const unsigned char retention_sig[] = {0x3d,0xe0,0x5a,0x7e,0xf3,0x0f,0x84,0x94,0x00,0x00,0x00};
#else
    static const unsigned char cleanup_sig[] = {
        0xb8,0xb3,0xd0,0x1a,0x01,0xe8,0x21,0x0c,0xf6,0xff,
        0x83,0xec,0x2c,0x56,0x8b,0xf1,0x8b,0x4e,0x20
    };
    static const unsigned char stay_sig[] = {
        0x66,0x8b,0x86,0xf0,0x00,0x00,0x00,0xc0,0xe8,0x04,
        0xf6,0xd0,0x24,0x01,0x5e,0xc3
    };
    static const unsigned char flags_sig[] = {
        0x8b,0x41,0x48,0x8b,0x4c,0x24,0x04,0x23,0xc1,
        0x2b,0xc1,0xf7,0xd8,0x1b,0xc0,0x40,0xc2,0x04,0x00
    };
    static const unsigned char payout_sig[] = {
        0x6a,0x08,0x8b,0xc8,0xff,0x52,0x58
    };
    static const unsigned char retention_sig[] = {
        0x3d,0xe0,0x5a,0x7e,0xf3,0x74,0x7f
    };
#endif
    HookSpec hooks[] = {
        {RETENTION_RVA, retention_sig, sizeof(retention_sig), (void *)hook_retention,
         &g_retention_trampoline},
        {CLEANUP_RVA, cleanup_sig, sizeof(cleanup_sig), (void *)hook_cleanup,
         (void **)&g_cleanup_original},
        {STAY_RVA, stay_sig, sizeof(stay_sig), (void *)hook_stay,
         &g_stay_trampoline},
        {FLAGS_RVA, flags_sig, sizeof(flags_sig), (void *)hook_flags,
         &g_flags_trampoline},
        {PAYOUT_RVA, payout_sig, sizeof(payout_sig), (void *)hook_payout,
         &g_payout_trampoline}
    };
    MH_STATUS status = MH_OK;
    HMODULE pinned;
    unsigned i, created = 0;
    unsigned char bytes[32];
    SYSTEMTIME now;
    (void)unused;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_PIN,
                           (LPCWSTR)(uintptr_t)&initialize_mod, &pinned)) return 0;
    ff_settings_load();
    if (!open_log()) {
        MessageBoxW(NULL, L"Die Einstellungen konnten in Dokumente "
                    L"nicht angelegt werden. Es wurden keine Änderungen aktiviert.",
                    L"Furnished Farewell", MB_OK | MB_ICONERROR);
        return 0;
    }
    GetLocalTime(&now);
    log_line("MishkaMidsummer Furnished Farewell " EDITION " " VERSION);
    log_line("Furniture preservation is active only after READY.");
    log_line("session %04u-%02u-%02u %02u:%02u:%02u pid=%lu",
             now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
             now.wSecond, GetCurrentProcessId());
    if (!supported_image()) goto unsupported;
#ifdef FF_EA
    const char *missing=ui_runtime_initialize();
    if (missing) {
        log_line("UI_DEPENDENCY_FAILED %s, no hooks installed",missing);
        return 0;
    }
    /* Allow the EA runtime to finish loading. Every mismatch remains passive. */
    Sleep(20000);
    uint32_t seh=(uint32_t)(g_image+0xf35d83u);
    memcpy(cleanup_sig+1,&seh,4);
    if (!ff_bytes(g_image+0xddd80au,(const unsigned char *)"\x8b\x03\x8b\xcb\xff\x90\xd4\x01\x00\x00\x84\xc0\x75\x0e",14)) goto unsupported;
    if (!ff_bytes(g_image+0xddd8d6u,(const unsigned char *)"\x8b\xc7\x3b\xfe\x0f\x85\x90\xfe\xff\xff",10)) goto unsupported;
    if (!ff_bytes(g_image+0x474eddu,(const unsigned char *)"\xff\x50\x10\x8b\xc8\x6a\x08\x8b\x10\x8b\x42\x60\xff\xd0\x84\xc0",16)) goto unsupported;
    if (!ff_bytes(g_image+0x4752d0u,(const unsigned char *)"\x83\xec\x0c\x56\x8d\x44\x24\x14\x50\x8d\x71\x5c\x8d\x44\x24\x08",16)) goto unsupported;
    if (!ff_bytes(g_image+0x1d6060u,(const unsigned char *)"\x8b\x09\x8b\x54\x24\x04\x8b\x41\x04\x89\x02\xc7\x42\x04\x00",15)) goto unsupported;
    if (!ff_bytes(g_image+0x52fb30u,(const unsigned char *)"\x66\x8b\x44\x24\x04\x66\x83\xf8\x71\x77\x0c\x98\x66\x8b\x84\x41",16)) goto unsupported;
    if (!ff_bytes(g_image+0xdd1c33u,(const unsigned char *)"\x8b\x07\x8b\xcf\xff\x50\x10",7)) goto unsupported;
    if (!ff_bytes(g_image+0x4cb490u,(const unsigned char *)"\x8b\x44\x24\x04\x83\xc8\x20\x09\x41\x60\xc2\x04\x00",13)) goto unsupported;
    if (!ff_bytes(g_image+0x4c9e60u,(const unsigned char *)"\x56\x68\x00\x04\x00\x00\x8d\x71\x18\xe8\x12\xae\x80\x00",14)) goto unsupported;
    if (!ff_bytes(g_image+0x533d74u,(const unsigned char *)"\xff\x90\xcc\x01\x00\x00\x85\xc0\x75\x15",10)) goto unsupported;
#endif
    for (i = 0; i < sizeof(hooks)/sizeof(hooks[0]); ++i) {
        if (!peek(g_image + hooks[i].rva, bytes, hooks[i].length) ||
            memcmp(bytes, hooks[i].signature, hooks[i].length)) {
            log_line("signature mismatch RVA=%08lx", (unsigned long)hooks[i].rva);
            goto unsupported;
        }
    }
    g_scope_tls = TlsAlloc();
    if (g_scope_tls == TLS_OUT_OF_INDEXES) {
        log_line("INITIALIZATION FAILED: thread-local scope unavailable; no hooks installed.");
        if (g_log!=INVALID_HANDLE_VALUE) FlushFileBuffers(g_log);
        return 0;
    }
    g_retention_skip = g_image + RETENTION_SKIP;
    g_stay_resume = g_image + STAY_RVA + 7;
    g_stay_caller = g_image + STAY_CALLER_RVA;
    g_value_caller = g_image + VALUE_CALLER_RVA;
    status = MH_Initialize();
    if (status != MH_OK) goto failed;
    for (i = 0; i < sizeof(hooks)/sizeof(hooks[0]); ++i) {
        status = MH_CreateHook((void *)(g_image + hooks[i].rva),
                               hooks[i].replacement, hooks[i].original);
        if (status != MH_OK) goto failed;
        ++created;
        status = MH_QueueEnableHook((void *)(g_image + hooks[i].rva));
        if (status != MH_OK) goto failed;
    }
    status = MH_ApplyQueued();
    if (status != MH_OK) goto failed;
    InterlockedExchange(&g_ready, 1);
    log_line("READY: furniture choice and column/window/ownable-car retention enabled; 5 native hooks; no file API observers; automatic lot cleaning not implemented.");
    FlushFileBuffers(g_log);
    return 0;
unsupported:
    log_line("UNSUPPORTED OR CONFLICTING IMAGE: no hooks installed; remove the old diagnostic ASI.");
    FlushFileBuffers(g_log);
    return 0;
failed:
    InterlockedExchange(&g_ready, 0);
    {
        unsigned unverified = 0;
        /* Never free a trampoline while a suspended caller may already be in
         * a passive C wrapper on its way to that trampoline. This module is
         * pinned; the bounded failure-only resources live until process exit.
         * All callbacks stay passive because READY was never reached. */
        for (i = 0; i < created; ++i) {
            MH_STATUS disabled = MH_DisableHook((void *)(g_image + hooks[i].rva));
            if (disabled != MH_OK && disabled != MH_ERROR_DISABLED) {
                ++unverified;
                log_line("ROLLBACK UNVERIFIED rva=%08lx error=%s; passive detour retained.",
                         (unsigned long)hooks[i].rva, MH_StatusToString(disabled));
            }
        }
        if (!created && g_scope_tls != TLS_OUT_OF_INDEXES && TlsFree(g_scope_tls))
            g_scope_tls = TLS_OUT_OF_INDEXES;
        log_line("INITIALIZATION FAILED: %s; features disabled; detours_unverified=%u; created=%u; callback resources retained.",
                 MH_StatusToString(status), unverified, created);
    }
    FlushFileBuffers(g_log);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        HANDLE thread;
        g_instance = instance;
        DisableThreadLibraryCalls(instance);
        thread = CreateThread(NULL, 0, initialize_mod, NULL, 0, NULL);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
/* Offline replay directory. A read-only, private list of locations in
 * this build, so that tests can execute the same stripped ASI we ship.
 * The only public interface is a constant version number. */
__declspec(dllexport) uint32_t __cdecl FurnishedFarewellBuild(void){return 0x00070101u;}
static const uintptr_t replay_map[] __attribute__((used))={
    0x4d4d5250u,0x35697641u,
    (uintptr_t)(&g_image),
    (uintptr_t)(&g_image_size),
    (uintptr_t)(&g_ready),
    (uintptr_t)(&g_scope_tls),
    (uintptr_t)(&g_choice_path),
    (uintptr_t)(ff_lot_key),
    (uintptr_t)(ff_lot_key_from_provider),
    (uintptr_t)(ff_write_decision),
    (uintptr_t)(ff_read_decision),
    (uintptr_t)(prepare_retention),
    (uintptr_t)(hook_retention),
    (uintptr_t)(hook_stay),
    (uintptr_t)(hook_flags),
    (uintptr_t)(hook_cleanup),
    (uintptr_t)(hook_payout),
    (uintptr_t)(prepare_value),
    (uintptr_t)(apply_stay),
    (uintptr_t)(trace_payout),
    (uintptr_t)(ff_show_choice),
    (uintptr_t)(initialize_mod),
    (uintptr_t)(&g_retention_skip),
    (uintptr_t)(&g_stay_caller),
    (uintptr_t)(&g_value_caller),
    (uintptr_t)(&g_stay_resume),
    (uintptr_t)(&g_cleanup_original),
    (uintptr_t)(&g_retention_trampoline),
    (uintptr_t)(&g_stay_trampoline),
    (uintptr_t)(&g_flags_trampoline),
    (uintptr_t)(&g_payout_trampoline),
    (uintptr_t)(MH_Initialize),
    (uintptr_t)(MH_CreateHook),
    (uintptr_t)(MH_QueueEnableHook),
    (uintptr_t)(MH_ApplyQueued),
    (uintptr_t)(&ff_look),
    (uintptr_t)(ff_settings_load),
    (uintptr_t)(ff_choice_proc),
#ifdef FF_EA
    (uintptr_t)(ui_runtime_initialize),
#else
    0,
#endif
};
