#ifndef PM_CONTROLS_H
#define PM_CONTROLS_H
#define PM_LEGACY_ACTIONS 14
/* Up, Down, Left, Right, A, B, X, Y, L1, R1, Select, Start, L2, R2, L3, R3. */
#define PM_ACTION_L3 PM_LEGACY_ACTIONS
#define PM_ACTION_R3 (PM_ACTION_L3 + 1)
#define PM_ACTIONS (PM_ACTION_R3 + 1)
#define PM_DEFAULT_KEYS {-1,-2,-3,-4,-7,'5',-5,-6,'*','#','0','2','1','3','7','9'}
#endif
