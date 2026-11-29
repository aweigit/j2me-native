#ifndef PM_LIBRARY_H
#define PM_LIBRARY_H
#include <stddef.h>
#include <limits.h>
#include "pm_controls.h"
#define PM_MAX_ENTRIES 1024
/* Button order is shared with the SDL runtime in pm_controls.h. */
extern const int pm_default_keys[PM_ACTIONS];
extern const char *pm_action_names[PM_ACTIONS];
typedef struct { int width,height; } PMResolution;
extern const PMResolution pm_resolutions[];
extern const int pm_resolution_count;
int pm_resolution_nearest(int width,int height);
typedef struct {
    char path[PATH_MAX], jad[PATH_MAX], name[512], version[128], vendor[256];
    char main_class[512], icon[512], id[17];
    int suggested_w,suggested_h,valid;
} PMGame;
typedef struct { int width,height,configured,keys[PM_ACTIONS]; } PMConfig;
typedef struct { char path[PATH_MAX],name[512];int directory; } PMEntry;
int pm_zip_read(const char *path,const char *entry,unsigned char **output,size_t *length,size_t limit);
int pm_property(const char *text,const char *key,char *out,size_t capacity);
int pm_jar_main_class(const char *path,char *output,size_t capacity);
/* Fast display metadata; does not calculate a persistent content ID. */
int pm_game_preview(const char *path,PMGame *game,char *error,size_t cap);
int pm_game_read(const char *path,PMGame *game,char *error,size_t cap);
int pm_scan(const char *root,const char *directory,PMEntry *entries,int capacity);
int pm_game_home(const char *root,const PMGame *game,char *home,size_t capacity);
int pm_config_load(const char *root,const PMGame *game,PMConfig *config);
int pm_config_save(const char *root,const PMGame *game,const PMConfig *config);
int pm_prepare_home(const char *root,const PMGame *game,char *home,size_t cap);
int pm_make_directories(const char *root);
int pm_key_allowed(int key);
#endif
