/*
 * LOGIC_ENGINE.c
 *
 * One cycle of a program: all rungs from the first to the last, like in a PLC. A rung sees what the rungs above it have
 * changed in the same cycle. There is no hardware and no waiting here, so it can be tested on a PC.
 */
#include <math.h>
#include <string.h>

#include "CALCULATION.h"
#include "LOGIC.h"

#define SAME 1e-6 // for EQ and NE: numbers of a slave are never exactly the same

static bool VALUE_NAME(const char *NAME, double *OUT, void *ARG) {
    const LOGIC_PROGRAM_t *P = ARG;
    for (int i = 0; i < P->TAG_COUNT; i++) {
        if (strcasecmp(P->TAGS[i].NAME, NAME) == 0) {
            *OUT = P->STATES[i].VALUE;
            return P->STATES[i].GOOD;
        }
    }
    return false;
}

/* false: a value in it is missing, or it has no result. */
static bool VALUE_OF(LOGIC_PROGRAM_t *P, const LOGIC_VALUE_t *V, double *OUT) {
    if (V->FORMULA != NULL) {
        return CALCULATE(V->FORMULA, VALUE_NAME, P, OUT) == NULL;
    }
    if (V->TAG >= 0) {
        *OUT = P->STATES[V->TAG].VALUE;
        return P->STATES[V->TAG].GOOD;
    }
    *OUT = V->NUMBER;
    return true;
}

bool LOGIC_TAG_ON(const LOGIC_PROGRAM_t *P, int TAG) {
    uint8_t KIND = P->TAGS[TAG].KIND;
    const LOGIC_STATE_t *S = &P->STATES[TAG];
    return KIND == TAG_TIMER || KIND == TAG_COUNTER ? S->DONE : S->VALUE != 0;
}

/* ==================== contacts ==================== */
static bool CONTACT_ON(LOGIC_PROGRAM_t *P, LOGIC_CONTACT_t *C) {
    const LOGIC_STATE_t *S = &P->STATES[C->TAG];
    if (!S->GOOD || C->TYPE == CONTACT_LOST) {
        C->KNOWN = false; // an edge counts only between two known states
        return !S->GOOD && C->TYPE == CONTACT_LOST;
    }
    bool ON = LOGIC_TAG_ON(P, C->TAG);
    if (C->TYPE == CONTACT_NO || C->TYPE == CONTACT_NC) {
        return ON == (C->TYPE == CONTACT_NO);
    }
    if (C->TYPE == CONTACT_RISE || C->TYPE == CONTACT_FALL) {
        bool EDGE = C->KNOWN && ON != C->LAST && ON == (C->TYPE == CONTACT_RISE);
        C->LAST = ON;
        C->KNOWN = true;
        return EDGE;
    }
    double B;
    if (!VALUE_OF(P, &C->VALUE, &B)) {
        return false;
    }
    double A = S->VALUE;
    double NEAR = SAME * fmax(1, fabs(B));
    switch (C->TYPE) {
    case CONTACT_GT:
        return A > B;
    case CONTACT_GE:
        return A >= B;
    case CONTACT_LT:
        return A < B;
    case CONTACT_LE:
        return A <= B;
    case CONTACT_EQ:
        return fabs(A - B) <= NEAR;
    default:
        return fabs(A - B) > NEAR;
    }
}

/* Every contact is looked at, also when the result is known already: edges must not be missed. */
static bool RUNG_ON(LOGIC_PROGRAM_t *P, const LOGIC_RUNG_t *R) {
    bool ALL = true, GROUP = false, BRANCH = true;
    for (int i = 0; i < R->CONTACTS; i++) {
        LOGIC_CONTACT_t *C = &P->CONTACTS[R->CONTACT + i];
        const LOGIC_CONTACT_t *NEXT = i + 1 < R->CONTACTS ? C + 1 : NULL;
        C->ON = CONTACT_ON(P, C);
        BRANCH = BRANCH && C->ON;
        if (NEXT == NULL || NEXT->BRANCH != C->BRANCH || NEXT->GROUP != C->GROUP) {
            GROUP = GROUP || BRANCH;
            BRANCH = true;
        }
        if (NEXT == NULL || NEXT->GROUP != C->GROUP) {
            ALL = ALL && GROUP;
            GROUP = false;
        }
    }
    return ALL;
}

/* ==================== outputs ==================== */
/* A slave value stays what the slave says. The program only wants a new one. */
static void PUT(LOGIC_PROGRAM_t *P, int TAG, double VALUE) {
    LOGIC_STATE_t *S = &P->STATES[TAG];
    if (P->TAGS[TAG].KIND == TAG_SLAVE) {
        S->WANT = VALUE;
        S->HAS_WANT = true;
        return;
    }
    S->VALUE = VALUE;
    S->GOOD = true;
}

/* SAME: ten times 0.1 s is a little less than 1 s for the processor. */
static void TIMER(LOGIC_STATE_t *S, uint8_t TYPE, bool ON, double PRESET, double SECONDS) {
    double END = PRESET - SAME;
    bool RISE = ON && !S->POWER;
    S->POWER = ON;
    if (TYPE == OUT_TON) {
        S->VALUE = ON ? fmin(RISE ? 0 : S->VALUE + SECONDS, PRESET) : 0;
        S->DONE = ON && S->VALUE >= END;
    } else if (TYPE == OUT_TOF) {
        S->VALUE = ON || !S->DONE ? 0 : fmin(S->VALUE + SECONDS, PRESET);
        S->DONE = ON || (S->DONE && S->VALUE < END);
    } else if (TYPE == OUT_TONR) { // only RESET sets it back
        S->VALUE = ON ? fmin(S->VALUE + (RISE ? 0 : SECONDS), PRESET) : S->VALUE;
        S->DONE = S->VALUE >= END;
    } else { // OUT_TP: a new pulse only after the end of the last one
        if (RISE && !S->DONE) {
            S->VALUE = 0;
            S->DONE = PRESET > 0;
        } else if (S->DONE) {
            S->VALUE = fmin(S->VALUE + SECONDS, PRESET);
            S->DONE = S->VALUE < END;
        }
    }
}

/* ==================== function blocks ==================== */
static double LIMITED(double V, double MIN, double MAX) {
    return fmin(fmax(V, MIN), MAX);
}

/* OUT = KP * (E + SUM - TD * SLOPE). The change of PV and not of E: a new set value gives no kick. */
static double PID(LOGIC_BLOCK_t *B, const double *A, double SECONDS) {
    double E = B->DIRECT ? A[PID_PV] - A[PID_SP] : A[PID_SP] - A[PID_PV];
    double WAIT = A[PID_TD] / 8; // filter of the change, else noise moves the output
    if (!B->RUN) {
        B->SUM = B->SLOPE = 0;
        B->PV = A[PID_PV];
    }
    if (SECONDS > 0) {
        double NEW = (A[PID_PV] - B->PV) / SECONDS * (B->DIRECT ? -1 : 1);
        B->SLOPE += (NEW - B->SLOPE) * SECONDS / (WAIT + SECONDS);
    }
    B->PV = A[PID_PV];
    double REST = E - A[PID_TD] * B->SLOPE;
    if (A[PID_AUTO] == 0) {
        double OUT = LIMITED(A[PID_MAN], A[PID_OUT_MIN], A[PID_OUT_MAX]);
        B->SUM = A[PID_TI] > 0 ? OUT / A[PID_KP] - REST : 0; // so AUTO goes on from here
        return OUT;
    }
    if (A[PID_TI] <= 0) {
        B->SUM = 0;
    } else {
        double SUM = B->SUM + E * SECONDS / A[PID_TI];
        double OUT = A[PID_KP] * (REST + SUM);
        /* At a limit the sum may only go back, else it would take long to leave the limit again. */
        if ((OUT <= A[PID_OUT_MAX] || E < 0) && (OUT >= A[PID_OUT_MIN] || E > 0)) {
            B->SUM = SUM;
        }
    }
    return LIMITED(A[PID_KP] * (REST + B->SUM), A[PID_OUT_MIN], A[PID_OUT_MAX]);
}

/* false: these parameters have no result. */
static bool BLOCK_VALUE(LOGIC_BLOCK_t *B, uint8_t TYPE, const double *A, double OLD, double SECONDS, double *OUT) {
    switch (TYPE) {
    case OUT_HYSTERESIS:
        /* Its own last result, not the tag: a slave answers late, and an interlock can hold the output off. */
        OLD = B->RUN ? B->SUM : 0;
        *OUT = A[1] >= A[2] ? A[0] >= A[1] || (OLD != 0 && A[0] > A[2]) : A[0] <= A[1] || (OLD != 0 && A[0] < A[2]);
        B->SUM = *OUT;
        return true;
    case OUT_BLINK:
        B->SUM = B->RUN ? B->SUM + SECONDS : 0;
        B->SUM = A[0] + A[1] > 0 ? fmod(B->SUM + SAME, A[0] + A[1]) : 0;
        *OUT = B->SUM < A[0];
        return A[0] > 0 && A[1] > 0;
    case OUT_SCALE:
        if (A[1] == A[2]) {
            return false;
        }
        *OUT = A[3] + LIMITED((A[0] - A[1]) / (A[2] - A[1]), 0, 1) * (A[4] - A[3]);
        return true;
    case OUT_LAG1:
        *OUT = B->RUN ? OLD + (A[0] - OLD) * SECONDS / (A[1] + SECONDS) : A[0];
        return A[1] > 0;
    case OUT_RAMP:
        *OUT = LIMITED(A[0], OLD - A[2] * SECONDS, OLD + A[1] * SECONDS);
        return A[1] > 0 && A[2] > 0;
    case OUT_INTEGRAL:
        *OUT = OLD + A[0] * SECONDS / A[1];
        return A[1] > 0;
    default:
        *OUT = PID(B, A, SECONDS);
        return A[PID_KP] > 0 && A[PID_OUT_MIN] < A[PID_OUT_MAX];
    }
}

/* The coils that need the last cycle. */
static void COIL_DO(LOGIC_PROGRAM_t *P, const LOGIC_OUT_t *X, bool ON) {
    LOGIC_BLOCK_t *B = X->BLOCK;
    const LOGIC_STATE_t *S = &P->STATES[X->TAG];
    bool RISE = ON && !B->RUN, FALL = !ON && B->RUN;
    bool OLD = (P->TAGS[X->TAG].KIND == TAG_SLAVE && S->HAS_WANT ? S->WANT : S->VALUE) != 0;
    double R = 0;
    B->RUN = ON;
    switch (X->TYPE) {
    case OUT_NCOIL:
        PUT(P, X->TAG, !ON);
        break;
    case OUT_PCOIL:
        PUT(P, X->TAG, RISE);
        break;
    case OUT_FCOIL:
        PUT(P, X->TAG, FALL);
        break;
    case OUT_TOGGLE:
        if (RISE) {
            PUT(P, X->TAG, !OLD);
        }
        break;
    default: // a reset without a value resets: a lost signal must not hold an output on
        R = VALUE_OF(P, &B->ARGS[0], &R) ? R : 1;
        PUT(P, X->TAG, X->TYPE == OUT_SR ? ON || (R == 0 && OLD) : R == 0 && (ON || OLD));
        break;
    }
}

static void BLOCK_DO(LOGIC_PROGRAM_t *P, const LOGIC_OUT_t *X, bool ON, double SECONDS) {
    const LOGIC_TAG_t *G = &P->TAGS[X->TAG];
    LOGIC_BLOCK_t *B = X->BLOCK;
    double A[LOGIC_ARGS_MAX], OUT = 0;
    if (X->TYPE >= OUT_NCOIL) {
        COIL_DO(P, X, ON);
        return;
    }
    bool GOOD = ON;
    for (int i = 0; GOOD && i < LOGIC_ARGS(X->TYPE); i++) {
        GOOD = VALUE_OF(P, &B->ARGS[i], &A[i]);
    }
    GOOD = GOOD && BLOCK_VALUE(B, X->TYPE, A, P->STATES[X->TAG].VALUE, SECONDS, &OUT) && isfinite(OUT);
    B->RUN = GOOD;
    bool ANALOG = G->KIND == TAG_PWM || G->KIND == TAG_DAC;
    if (GOOD) {
        PUT(P, X->TAG, LIMITED(OUT, G->MIN, G->MAX));
    } else if (X->TYPE == OUT_HYSTERESIS || X->TYPE == OUT_BLINK) {
        PUT(P, X->TAG, 0);
    } else if (ANALOG && (ON || X->TYPE == OUT_PID)) {
        PUT(P, X->TAG, G->SAFE);
    } else if (X->TYPE == OUT_PID && VALUE_OF(P, &B->ARGS[PID_OUT_MIN], &OUT)) {
        PUT(P, X->TAG, LIMITED(OUT, G->MIN, G->MAX)); // no output stage has a SAFE value here, the lowest is off
    }
}

static void OUT_DO(LOGIC_PROGRAM_t *P, const LOGIC_OUT_t *X, bool ON, double SECONDS) {
    const LOGIC_TAG_t *G = &P->TAGS[X->TAG];
    LOGIC_STATE_t *S = &P->STATES[X->TAG];
    if (X->BLOCK != NULL) {
        BLOCK_DO(P, X, ON, SECONDS);
        return;
    }
    double V = 0;
    bool HAS = X->TYPE < OUT_TON || X->TYPE == OUT_CTD || VALUE_OF(P, &X->VALUE, &V);
    switch (X->TYPE) {
    case OUT_COIL:
        PUT(P, X->TAG, ON);
        break;
    case OUT_SET:
        if (ON) {
            PUT(P, X->TAG, 1);
        }
        break;
    case OUT_RESET:
        if (ON) {
            PUT(P, X->TAG, 0);
            S->DONE = false;
        }
        break;
    case OUT_CTU:
    case OUT_CTD: {
        /* Up and down have their own rungs, so each direction needs its own memory of the last cycle. */
        bool *LAST = X->TYPE == OUT_CTU ? &S->POWER : &S->BLOCKED;
        S->PRESET = X->TYPE == OUT_CTU && HAS ? V : S->PRESET;
        S->VALUE += ON && !*LAST ? (X->TYPE == OUT_CTU ? 1 : -1) : 0;
        *LAST = ON;
        break;
    }
    case OUT_MOVE:
        if (ON && HAS) {
            PUT(P, X->TAG, fmin(fmax(V, G->MIN), G->MAX));
        } else if (ON && (G->KIND == TAG_PWM || G->KIND == TAG_DAC)) {
            PUT(P, X->TAG, G->SAFE); // the measured value is lost, so the output does not stay where it was
        }
        break;
    default:
        TIMER(S, X->TYPE, ON && HAS, V, SECONDS);
        break;
    }
}

/* ==================== cycle ==================== */
/* An output that is on keeps the others off. If two come on together, the first one in the list wins. ON has the
 * outputs that were on after the last cycle. */
static void INTERLOCKS(LOGIC_PROGRAM_t *P, uint64_t ON) {
    uint64_t NOW = 0;
    for (int ROUND = 0; ROUND < 2; ROUND++) { // first those that stay on, then the new ones
        for (int i = 0; i < P->TAG_COUNT; i++) {
            bool WAS = ON >> i & 1;
            LOGIC_STATE_t *S = &P->STATES[i];
            if (P->TAGS[i].KIND != TAG_OUTPUT || WAS != (ROUND == 0)) {
                continue;
            }
            /* One that goes off in this cycle still counts, so there is at least one cycle between the two. */
            S->BLOCKED = S->VALUE != 0 && (P->TAGS[i].INTERLOCK & (NOW | (ROUND == 1 ? ON : 0))) != 0;
            S->VALUE = S->BLOCKED ? 0 : S->VALUE;
            NOW |= S->VALUE != 0 ? 1ULL << i : 0;
        }
    }
}

void LOGIC_SOLVE(LOGIC_PROGRAM_t *P, uint32_t MS) {
    uint64_t ON = 0;
    for (int i = 0; i < P->TAG_COUNT; i++) {
        LOGIC_STATE_t *S = &P->STATES[i];
        ON |= P->TAGS[i].KIND == TAG_OUTPUT && S->VALUE != 0 ? 1ULL << i : 0;
    }
    for (int i = 0; i < P->RUNG_COUNT; i++) {
        LOGIC_RUNG_t *R = &P->RUNGS[i];
        if (R->OFF) {
            continue;
        }
        R->ON = RUNG_ON(P, R);
        for (int k = 0; k < R->OUTS; k++) {
            OUT_DO(P, &P->OUTS[R->OUT + k], R->ON, MS / 1000.0);
        }
        for (int k = 0; k < R->OUTS; k++) { // a RESET of a counter in a later rung counts at once
            int T = P->OUTS[R->OUT + k].TAG;
            LOGIC_STATE_t *S = &P->STATES[T];
            S->DONE = P->TAGS[T].KIND == TAG_COUNTER ? S->VALUE >= S->PRESET && S->PRESET > 0 : S->DONE;
        }
    }
    INTERLOCKS(P, ON);
    for (int i = 0; i < P->TAG_COUNT; i++) {
        if (P->TAGS[i].PULSE && P->TAGS[i].KIND == TAG_BIT) {
            P->STATES[i].VALUE = 0;
        }
    }
}
