#ifndef PM_SETTINGS_H
#define PM_SETTINGS_H
#include <stddef.h>
#define PM_PROPERTY_CAP 128
#define PM_DEFAULT_PLATFORM "GenericMIDP"
#define PM_DEFAULT_PROFILES "MIDP-2.0"
#define PM_DEFAULT_CONFIGURATION "CLDC-1.1"
#define PM_DEFAULT_ENCODING "UTF-8"
typedef enum { PM_THEME_CLASSIC, PM_THEME_POP, PM_THEME_RETRO, PM_THEME_TERMINAL, PM_THEME_COUNT } PMTheme;
typedef struct {
    int english,menu_button;
    char platform[PM_PROPERTY_CAP],profiles[PM_PROPERTY_CAP];
    char configuration[PM_PROPERTY_CAP],encoding[PM_PROPERTY_CAP];
    int frame_limit;
    PMTheme theme;
} PMLauncherSettings;
const char *pm_settings_theme_name(PMTheme theme);
const char *pm_settings_locale(const PMLauncherSettings *settings);
int pm_settings_load(const char *root,PMLauncherSettings *settings);
int pm_settings_save(const char *root,const PMLauncherSettings *settings);
#endif
