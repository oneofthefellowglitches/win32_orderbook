#ifndef ORDER_BOOK_H
#define ORDER_BOOK_H

#include <immintrin.h>
#include <stdint.h>

#define AVX2_GATHER_COUNT 4
#define ORDER_CACHELINE 64

// One price-level holds 4 slots (contiguous for MSVC-friendly vector loads)
typedef struct __declspec(align(ORDER_CACHELINE)) {
    double prices[AVX2_GATHER_COUNT];
    int quantities[AVX2_GATHER_COUNT];
    uint8_t valid[AVX2_GATHER_COUNT];
    char _pad[ORDER_CACHELINE - (sizeof(double)*AVX2_GATHER_COUNT + sizeof(int)*AVX2_GATHER_COUNT + sizeof(uint8_t)*AVX2_GATHER_COUNT) % ORDER_CACHELINE];
} AVX2GatherLevel;

typedef struct __declspec(align(ORDER_CACHELINE)) {
    AVX2GatherLevel bids[256];
    AVX2GatherLevel asks[256];
    volatile int bids_count;
    volatile int asks_count;
    char _pad2[ORDER_CACHELINE];
} SparseOrderBook;

// APIs
void sparse_order_book_init(SparseOrderBook* ob);
int sparse_order_book_find_price_level(SparseOrderBook* ob, double target_price, int is_bid);
void sparse_order_book_match_orders(SparseOrderBook* ob, double incoming_price, int quantity, int is_bid);

#endif // ORDER_BOOK_H