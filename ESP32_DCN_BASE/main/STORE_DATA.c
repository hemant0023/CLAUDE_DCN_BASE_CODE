/*
 * STORE_DATA.c - see STORE_DATA.h
 *
 * The lock of the SD card also protects the lists here.
 */
#include "STORE_DATA.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <esp_log.h>
#include "ACTIVITY_LOG.h"
#include "HEAP_DEBUG.h"
#include "SD_CARD.h"

#define FOLDER MOUNT_POINT "/STORE"
#define FILE_LIMIT (256 * 1024)
#define LIST_LIMIT (50u * 1024 * 1024) // TODO: CONFIRM. For each of the two lists
#define MESSAGE_MAX (32 * 1024)
#define SAVE_EVERY 20 // messages between two writes of the position
#define PATH_MAX_ 48

static const char *TAG = "STORE";
static const char *const NAMES[STORE_COUNT] = {"MQTT", "HTTP", "CLOUD"};

typedef struct {
    bool OPEN;                // the folder is read
    uint32_t FIRST, LAST;     // file numbers. New messages go to LAST
    uint32_t SENT_TO;         // place in FIRST
    uint32_t LAST_SIZE, SIZE; // bytes of LAST, bytes of all files
    uint32_t NEXT_AT;         // end of the message that STORE_FIRST gave
    uint32_t NEXT_FILE;
    int UNSAVED;
    uint32_t KEPT, SENT, LOST;
} LIST_t;
static LIST_t LISTS[STORE_COUNT];

static void FILE_PATH(char P[PATH_MAX_], int I, uint32_t N) {
    snprintf(P, PATH_MAX_, FOLDER "/%s/%08lu.TXT", NAMES[I], (unsigned long)N);
}

static uint32_t FILE_SIZE(int I, uint32_t N) {
    char P[PATH_MAX_];
    struct stat S;
    FILE_PATH(P, I, N);
    return stat(P, &S) == 0 ? (uint32_t)S.st_size : 0;
}

static uint32_t POSITION_CHECK(uint32_t A, uint32_t B) {
    return (A * 2654435761u) ^ B ^ 0x5A5A1234u;
}

/* A damaged file is not used. Then the oldest file is sent from its start: twice is better than never. */
static void POSITION_WRITE(int I) {
    LIST_t *L = &LISTS[I];
    char P[PATH_MAX_];
    snprintf(P, sizeof(P), FOLDER "/%s/POSITION", NAMES[I]);
    FILE *F = fopen(P, "w");
    if (F != NULL) {
        fprintf(F, "%lu %lu %lu\n", (unsigned long)L->FIRST, (unsigned long)L->SENT_TO,
                (unsigned long)POSITION_CHECK(L->FIRST, L->SENT_TO));
        fflush(F);
        fsync(fileno(F));
        fclose(F);
        L->UNSAVED = 0;
    }
}

static void POSITION_READ(int I) {
    LIST_t *L = &LISTS[I];
    char P[PATH_MAX_];
    unsigned long A = 0, B = 0, C = 0;
    snprintf(P, sizeof(P), FOLDER "/%s/POSITION", NAMES[I]);
    FILE *F = fopen(P, "r");
    if (F == NULL) {
        return;
    }
    int N = fscanf(F, "%lu %lu %lu", &A, &B, &C);
    fclose(F);
    if (N == 3 && C == POSITION_CHECK(A, B) && A == L->FIRST && B <= FILE_SIZE(I, A)) {
        L->SENT_TO = B;
    }
}

/* Reads the folder once, and again after the card was missing. The card is locked. */
static bool OPEN(int I) {
    LIST_t *L = &LISTS[I];
    char P[PATH_MAX_];
    if (!SD_CARD_INITALIZE_SUCCESS_FLAG) {
        L->OPEN = false;
        return false;
    }
    if (L->OPEN) {
        return true;
    }
    mkdir(FOLDER, 0777); // an error only says that it is there
    snprintf(P, sizeof(P), FOLDER "/%s", NAMES[I]);
    mkdir(P, 0777);
    DIR *D = opendir(P);
    if (D == NULL) {
        return false;
    }
    L->FIRST = 0;
    L->LAST = 0;
    L->SIZE = 0;
    L->SENT_TO = 0;
    L->NEXT_AT = 0;
    for (struct dirent *E = readdir(D); E != NULL; E = readdir(D)) {
        char *END;
        uint32_t N = strtoul(E->d_name, &END, 10);
        if (N == 0 || strcasecmp(END, ".TXT") != 0) {
            continue;
        }
        L->FIRST = L->FIRST == 0 || N < L->FIRST ? N : L->FIRST;
        L->LAST = N > L->LAST ? N : L->LAST;
        L->SIZE += FILE_SIZE(I, N);
    }
    closedir(D);
    /* The last line may be cut off by a power cut, so new messages start a new file. */
    L->LAST++;
    L->LAST_SIZE = 0;
    L->FIRST = L->FIRST == 0 ? L->LAST : L->FIRST;
    POSITION_READ(I);
    L->OPEN = true;
    ESP_LOGI(TAG, "%s: %lu bytes from before", NAMES[I], (unsigned long)(L->SIZE - L->SENT_TO));
    return true;
}

/* Deletes the oldest file. */
static void FIRST_DELETE(int I) {
    LIST_t *L = &LISTS[I];
    char P[PATH_MAX_];
    uint32_t N = FILE_SIZE(I, L->FIRST);
    FILE_PATH(P, I, L->FIRST);
    if (remove(P) != 0 && errno != ENOENT) {
        ESP_LOGE(TAG, "%s not deleted, error %d", P, errno);
    }
    L->SIZE -= N < L->SIZE ? N : L->SIZE;
    L->SENT_TO = 0;
    L->NEXT_AT = 0;
    if (L->FIRST == L->LAST) {
        L->LAST++;
        L->LAST_SIZE = 0;
    }
    L->FIRST++;
    POSITION_WRITE(I);
}

static void OLDEST_LOST(int I, const char *WHY) {
    FIRST_DELETE(I);
    LISTS[I].LOST++;
    ACTIVITY_LOGF("ERROR", "STORE", "%s: the oldest stored data were deleted: %s", NAMES[I], WHY);
}

static bool APPEND(int I, const char *MESSAGE, size_t N) {
    LIST_t *L = &LISTS[I];
    char P[PATH_MAX_];
    FILE_PATH(P, I, L->LAST);
    FILE *F = fopen(P, "a");
    if (F == NULL) {
        return false;
    }
    errno = 0;
    bool OK = fwrite(MESSAGE, 1, N, F) == N && fputc('\n', F) == '\n' && fflush(F) == 0 && fsync(fileno(F)) == 0;
    int WHY = errno;
    OK = fclose(F) == 0 && OK;
    uint32_t NOW = FILE_SIZE(I, L->LAST);
    L->SIZE += NOW - L->LAST_SIZE;
    L->LAST_SIZE = NOW;
    if (!OK || NOW >= FILE_LIMIT) { // after an error the rest of a line is there: go on in a new file
        L->LAST++;
        L->LAST_SIZE = 0;
    }
    errno = WHY;
    return OK;
}

bool STORE_PUT(STORE_LIST_t I, const char *MESSAGE) {
    LIST_t *L = &LISTS[I];
    size_t N = strlen(MESSAGE);
    bool OK = false;
    if (N == 0 || N > MESSAGE_MAX || strchr(MESSAGE, '\n') != NULL || !SD_CARD_Lock()) {
        L->LOST++;
        return false;
    }
    if (OPEN(I)) {
        if (L->SIZE + N > LIST_LIMIT) {
            OLDEST_LOST(I, "size limit");
        }
        OK = APPEND(I, MESSAGE, N);
        if (!OK && errno == ENOSPC && L->FIRST < L->LAST - 1) {
            OLDEST_LOST(I, "SD card full");
            OK = APPEND(I, MESSAGE, N);
        }
    }
    L->KEPT += OK;
    L->LOST += !OK;
    if (!OK) {
        L->OPEN = false; // read again, the card may be another one
        ESP_LOGE(TAG, "%s: message not kept: %s", NAMES[I],
                 SD_CARD_INITALIZE_SUCCESS_FLAG ? strerror(errno) : "no card");
    }
    SD_CARD_Unlock();
    return OK;
}

typedef enum { GOT, END_OF_FILE, READ_ERROR } READ_t;

/* The next whole line of FIRST. A line without its end is the rest of a power cut. The card is locked. */
static READ_t LINE_READ(int I, char **OUT) {
    LIST_t *L = &LISTS[I];
    char P[PATH_MAX_];
    READ_t R = READ_ERROR;
    int C = EOF;
    size_t N = 0;
    FILE_PATH(P, I, L->FIRST);
    FILE *F = fopen(P, "r");
    if (F == NULL) {
        return errno == ENOENT ? END_OF_FILE : READ_ERROR;
    }
    if (fseek(F, L->SENT_TO, SEEK_SET) == 0) {
        while (N <= MESSAGE_MAX && (C = fgetc(F)) != EOF && C != '\n') {
            N++;
        }
        R = ferror(F) ? READ_ERROR : C == '\n' && N > 0 ? GOT : END_OF_FILE;
    }
    if (R == GOT) {
        char *T = fseek(F, L->SENT_TO, SEEK_SET) == 0 ? MEMORY_GET(N + 1) : NULL;
        if (T != NULL && fread(T, 1, N, F) == N) {
            T[N] = '\0';
            L->NEXT_AT = L->SENT_TO + N + 1;
            L->NEXT_FILE = L->FIRST;
            *OUT = T;
        } else {
            free(T);
            R = READ_ERROR;
        }
    }
    fclose(F);
    return R;
}

char *STORE_FIRST(STORE_LIST_t I) {
    LIST_t *L = &LISTS[I];
    char *T = NULL;
    bool EMPTY = L->OPEN && L->FIRST == L->LAST && L->SENT_TO >= L->LAST_SIZE;
    if (!SD_CARD_INITALIZE_SUCCESS_FLAG || EMPTY || !SD_CARD_Lock()) {
        return NULL;
    }
    if (OPEN(I)) {
        while (LINE_READ(I, &T) == END_OF_FILE && L->FIRST < L->LAST) {
            FIRST_DELETE(I);
        }
    }
    SD_CARD_Unlock();
    return T;
}

void STORE_NEXT(STORE_LIST_t I) {
    LIST_t *L = &LISTS[I];
    if (!SD_CARD_Lock()) {
        return; // sent once more
    }
    /* The file may be gone meanwhile because of the limit. */
    if (L->OPEN && L->NEXT_AT > L->SENT_TO && L->NEXT_FILE == L->FIRST) {
        L->SENT_TO = L->NEXT_AT;
        L->SENT++;
        L->UNSAVED++;
        if (L->FIRST == L->LAST && L->SENT_TO >= L->LAST_SIZE) {
            FIRST_DELETE(I); // everything is sent
        } else if (L->UNSAVED >= SAVE_EVERY) {
            POSITION_WRITE(I);
        }
    }
    SD_CARD_Unlock();
}

void STORE_STATE(STORE_LIST_t I, STORE_STATE_t *O) {
    const LIST_t *L = &LISTS[I];
    memset(O, 0, sizeof(*O));
    O->CARD = SD_CARD_INITALIZE_SUCCESS_FLAG;
    O->BYTES = O->CARD && L->OPEN && L->SIZE > L->SENT_TO ? L->SIZE - L->SENT_TO : 0;
    O->KEPT = L->KEPT;
    O->SENT = L->SENT;
    O->LOST = L->LOST;
}
