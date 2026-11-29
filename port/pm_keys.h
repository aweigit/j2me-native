#ifndef PM_KEYS_H
#define PM_KEYS_H
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "pm_controls.h"
static int pm_keys[PM_ACTIONS]=PM_DEFAULT_KEYS;
static void pm_load_keys(void) {
    const char *p=getenv("PHONEME_KEYMAP");
    int values[PM_ACTIONS]=PM_DEFAULT_KEYS;
    if(!p)return;
    for(int i=0;i<PM_ACTIONS;i++) {
        char *end;long k=strtol(p,&end,10);
        if(end==p||!(k==0||(k>=-11&&k<=-1)||(k>='0'&&k<='9')||k=='*'||k=='#'))return;
        values[i]=(int)k;
        if(!*end) {
            if(i+1==PM_ACTIONS || i+1==PM_LEGACY_ACTIONS)
                memcpy(pm_keys,values,sizeof(values));
            return;
        }
        if(*end!=',')return;
        p=end+1;
    }
}
#endif
