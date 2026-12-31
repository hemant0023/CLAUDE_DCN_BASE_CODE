/*
 * LORA_PAYLOAD.c - see LORA_PAYLOAD.h
 */
#include "LORA_PAYLOAD.h"

#include <string.h>
#include <mbedtls/ccm.h>

void LORA_PUT(uint8_t *P, size_t *N, uint32_t V, int BYTES){ for (int i = 0; i < BYTES; i++) P[(*N)++] = V >> (8 * i); }
uint32_t LORA_GET(const uint8_t *P, int BYTES){ uint32_t V = 0; for (int i = 0; i < BYTES; i++) V |= (uint32_t)P[i] << (8 * i); return V; }

bool LORA_ADD(LORA_RECORDS_t *R, LORA_RECORD_t TYPE, const uint8_t *DATA, size_t N){
    if (N > 255 || R->N + 2 + N > R->LIMIT || R->N + 2 + N > sizeof(R->B)) return false;
    R->B[R->N++] = TYPE;
    R->B[R->N++] = N;
    memcpy(R->B + R->N, DATA, N);
    R->N += N;
    return true;
}

bool LORA_NEXT(const uint8_t *B, size_t N, size_t *AT, uint8_t *TYPE, const uint8_t **DATA, uint8_t *LEN){
    if (*AT + 2 > N || *AT + 2 + B[*AT + 1] > N) return false;
    *TYPE = B[*AT]; *LEN = B[*AT + 1]; *DATA = B + *AT + 2;
    *AT += 2 + *LEN;
    return true;
}

static bool KEY_LOAD(mbedtls_ccm_context *C, const uint8_t KEY[16], const uint8_t *HEADER, uint8_t NONCE[13]){
    mbedtls_ccm_init(C);
    memset(NONCE, 0, 13);
    memcpy(NONCE, HEADER, LORA_HEADER);
    return mbedtls_ccm_setkey(C, MBEDTLS_CIPHER_ID_AES, KEY, 128) == 0;
}

size_t LORA_CLOSE(const uint8_t KEY[16], const LORA_ADDRESS_t *A, const LORA_RECORDS_t *R, uint8_t OUT[LORA_FRAME_MAX]){
    mbedtls_ccm_context C;
    uint8_t NONCE[13];
    size_t N = 0;
    if (!R->N || R->N + LORA_HEADER + LORA_TAG > LORA_FRAME_MAX) return 0;
    LORA_PUT(OUT, &N, LORA_VERSION, 1); LORA_PUT(OUT, &N, A->NETWORK, 2); LORA_PUT(OUT, &N, A->FROM, 2); LORA_PUT(OUT, &N, A->TO, 2); LORA_PUT(OUT, &N, A->COUNTER, 4);
    bool OK = KEY_LOAD(&C, KEY, OUT, NONCE) && mbedtls_ccm_encrypt_and_tag(&C, R->N, NONCE, sizeof(NONCE), OUT, LORA_HEADER, R->B, OUT + N, OUT + N + R->N, LORA_TAG) == 0;
    mbedtls_ccm_free(&C);
    return OK ? N + R->N + LORA_TAG : 0;
}

size_t LORA_OPEN(const uint8_t KEY[16], const uint8_t *F, size_t N, LORA_ADDRESS_t *A, uint8_t OUT[LORA_FRAME_MAX]){
    mbedtls_ccm_context C;
    uint8_t NONCE[13];
    if (N <= LORA_HEADER + LORA_TAG || N > LORA_FRAME_MAX || F[0] != LORA_VERSION) return 0;
    size_t L = N - LORA_HEADER - LORA_TAG;
    *A = (LORA_ADDRESS_t){.NETWORK = LORA_GET(F + 1, 2), .FROM = LORA_GET(F + 3, 2), .TO = LORA_GET(F + 5, 2), .COUNTER = LORA_GET(F + 7, 4)};
    bool OK = KEY_LOAD(&C, KEY, F, NONCE) && mbedtls_ccm_auth_decrypt(&C, L, NONCE, sizeof(NONCE), F, LORA_HEADER, F + LORA_HEADER, OUT, F + LORA_HEADER + L, LORA_TAG) == 0;
    mbedtls_ccm_free(&C);
    return OK ? L : 0;
}

uint32_t LORA_AIR_TIME(size_t N, int SF, int BW, int CR){
    uint32_t SYMBOL_US = (1000u << SF) / BW;
    int SLOW = SYMBOL_US > 16000, BITS = 8 * (int)N - 4 * SF + 28 + 16, PER = 4 * (SF - 2 * SLOW);
    uint32_t SYMBOLS = 8 + (BITS > 0 ? (BITS + PER - 1) / PER * CR : 0);
    return (SYMBOL_US * (4 * SYMBOLS + 49) / 4 + 999) / 1000;          // 49 / 4 = preamble of 8 + 4.25
}
