/* order_book.c */
#include "order_book.h"

/* CRT-free helpers */
typedef unsigned long DWORD;
typedef int BOOL;
typedef void *HANDLE;
#define STD_OUTPUT_HANDLE ((DWORD)-11)
extern HANDLE __stdcall GetStdHandle(DWORD nStdHandle);
extern BOOL __stdcall WriteConsoleA(HANDLE hConsoleOutput, const void* lpBuffer, unsigned long nNumberOfCharsToWrite, unsigned long* lpNumberOfCharsWritten, void* lpReserved);
extern void __stdcall ExitProcess(unsigned int uExitCode);

int _fltused = 0;               /* satisfy floating-point helper */
void __cdecl __chkstk(void) {}  /* no-op; ensure stack frames stay small */

/* simple zeroing without CRT */
static void zero_bytes(void* p, unsigned int n) {
    unsigned char* b = (unsigned char*)p;
    while (n--) *b++ = 0;
}

/* memset ... */
#pragma function(memset)
#include <stddef.h>

void *memset(void *s, int c, size_t n) {
    unsigned char *p = (unsigned char*)s;
    while (n--) *p++ = (unsigned char)c;
    return s;
}

#include <stdarg.h>
typedef unsigned long DWORD;
typedef void* HANDLE;
extern HANDLE __stdcall GetStdHandle(DWORD nStdHandle);
extern int __stdcall WriteConsoleA(HANDLE hConsoleOutput, const void* lpBuffer, unsigned long nNumberOfCharsToWrite, unsigned long* lpNumberOfCharsWritten, void* lpReserved);
#define STD_OUTPUT_HANDLE ((DWORD)-11)

/* small helpers (no CRT) */
static size_t cf_strlen(const char* s) {
    const char* p = s;
    while (*p) ++p;
    return (size_t)(p - s);
}
static void cf_reverse(char* s, int len) {
    int i = 0, j = len - 1;
    while (i < j) { char t = s[i]; s[i++] = s[j]; s[j--] = t; }
}
static int cf_itoa(int v, char* buf) {
    int i = 0;
    int neg = 0;
    long long x = v;
    if (x < 0) { neg = 1; x = -x; }
    if (x == 0) buf[i++] = '0';
    while (x) { buf[i++] = (char)('0' + (x % 10)); x /= 10; }
    if (neg) buf[i++] = '-';
    cf_reverse(buf, i);
    buf[i] = '\0';
    return i;
}
static int cf_utoa(unsigned int v, char* buf) {
    int i = 0;
    unsigned int x = v;
    if (x == 0) buf[i++] = '0';
    while (x) { buf[i++] = (char)('0' + (x % 10)); x /= 10; }
    cf_reverse(buf, i);
    buf[i] = '\0';
    return i;
}
/* simple fixed-3-decimal ftoa; rounds toward nearest */
static int cf_ftoa(double d, char* buf) {
    int i = 0;
    if (d < 0) { buf[i++] = '-'; d = -d; }
    long long ip = (long long)d;
    double frac = d - (double)ip;
    /* integer part */
    char tmp[32];
    int il = 0;
    if (ip == 0) tmp[il++] = '0';
    while (ip) { tmp[il++] = (char)('0' + (ip % 10)); ip /= 10; }
    for (int k = il-1; k >= 0; --k) buf[i++] = tmp[k];
    buf[i++] = '.';
    /* 3 decimal places */
    int frac3 = (int)(frac * 1000.0 + 0.5); /* round */
    /* ensure 3 digits */
    buf[i+2] = (char)('0' + (frac3 % 10)); frac3 /= 10;
    buf[i+1] = (char)('0' + (frac3 % 10)); frac3 /= 10;
    buf[i+0] = (char)('0' + (frac3 % 10));
    i += 3;
    buf[i] = '\0';
    return i;
}

/* CRT-free printf replacement (supports %d %u %s %f) */
int crt_printf(const char* fmt, ...) {
    char out[512];
    int outpos = 0;
    va_list ap;
    va_start(ap, fmt);
    for (const char* p = fmt; *p && outpos < (int)sizeof(out)-1; ++p) {
        if (*p != '%') { out[outpos++] = *p; continue; }
        ++p;
        if (!*p) break;
        if (*p == 'd') {
            char num[32]; cf_itoa(va_arg(ap, int), num);
            for (const char* q = num; *q && outpos < (int)sizeof(out)-1; ++q) out[outpos++] = *q;
        } else if (*p == 'u') {
            char num[32]; cf_utoa(va_arg(ap, unsigned int), num);
            for (const char* q = num; *q && outpos < (int)sizeof(out)-1; ++q) out[outpos++] = *q;
        } else if (*p == 's') {
            const char* s = va_arg(ap, const char*);
            if (!s) s = "(null)";
            for (const char* q = s; *q && outpos < (int)sizeof(out)-1; ++q) out[outpos++] = *q;
        } else if (*p == 'f') {
            char num[64]; cf_ftoa(va_arg(ap, double), num);
            for (const char* q = num; *q && outpos < (int)sizeof(out)-1; ++q) out[outpos++] = *q;
        } else {
            /* unknown: emit literally */
            out[outpos++] = '%';
            out[outpos++] = *p;
        }
    }
    out[outpos] = '\0';
    va_end(ap);

    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!h) return outpos;
    unsigned long written = 0;
    WriteConsoleA(h, out, (unsigned long)outpos, &written, 0);
    return (int)written;
}

#include <intrin.h> /* for _BitScanForward */
#include <immintrin.h>

void sparse_order_book_init(SparseOrderBook* ob) {
    zero_bytes(ob, (unsigned int)sizeof(SparseOrderBook));
}

int sparse_order_book_find_price_level(SparseOrderBook* ob, double target_price, int is_bid) {
    AVX2GatherLevel* levels = is_bid ? ob->bids : ob->asks;
    __m256d target = _mm256_set1_pd(target_price);

    for (int i = 0; i < 256; ++i) {
        if (!(levels[i].valid[0] | levels[i].valid[1] | levels[i].valid[2] | levels[i].valid[3])) continue;
        __m256d prices = _mm256_loadu_pd(levels[i].prices);
        __m256d cmp = _mm256_cmp_pd(prices, target, _CMP_EQ_OQ);
        int mask = _mm256_movemask_pd(cmp);
        if (mask) {
            unsigned long pos;
            _BitScanForward(&pos, (unsigned long)mask);
            return i * AVX2_GATHER_COUNT + (int)pos;
        }
    }
    return -1;
}

void sparse_order_book_match_orders(SparseOrderBook* ob, double incoming_price, int quantity, int is_bid) {
    AVX2GatherLevel* levels = is_bid ? ob->asks : ob->bids;
    __m256d target = _mm256_set1_pd(incoming_price);

    for (int i = 0; i < 256 && quantity > 0; ++i) {
        if (!(levels[i].valid[0] | levels[i].valid[1] | levels[i].valid[2] | levels[i].valid[3])) continue;
        __m256d prices = _mm256_loadu_pd(levels[i].prices);
        __m256d cmp = is_bid ? _mm256_cmp_pd(prices, target, _CMP_LE_OQ) : _mm256_cmp_pd(prices, target, _CMP_GE_OQ);
        int mask = _mm256_movemask_pd(cmp);

        while (mask && quantity > 0) {
            unsigned long pos;
            _BitScanForward(&pos, (unsigned long)mask);
            int idx = (int)pos;
            mask &= ~(1 << idx);
            if (!levels[i].valid[idx]) continue;
            int avail = levels[i].quantities[idx];
            if (avail <= quantity) {
                quantity -= avail;
                levels[i].quantities[idx] = 0;
                levels[i].valid[idx] = 0;
            } else {
                levels[i].quantities[idx] = avail - quantity;
                quantity = 0;
                break;
            }
        }
    }
}



int main() {
    SparseOrderBook ob;
    sparse_order_book_init(&ob);

    // insert one ask at level 0 slot 0
    ob.asks[0].prices[0] = 100.5;
    ob.asks[0].quantities[0] = 10;
    ob.asks[0].valid[0] = 1;

    int idx = sparse_order_book_find_price_level(&ob, 100.5, 0); // search asks
    crt_printf("found ask index = %d\n", idx);
    
    sparse_order_book_match_orders(&ob, 101.0, 5, 1); // incoming bid at 101 matches asks <=101
    crt_printf("post-match qty = %d, valid = %d\n", ob.asks[0].quantities[0], ob.asks[0].valid[0]);

    return 0;
}

void __cdecl WinMainCRTStartup() {
    int r = main();
    ExitProcess((unsigned int)r);
}
