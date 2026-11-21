/* SDL2 tone output for the TrimUI port. */
#include <kni.h>
#ifdef TRIMUI_BRICK
#include <math.h>
#include <trimui_bridge.h>
#endif
KNIEXPORT KNI_RETURNTYPE_BOOLEAN
KNIDECL(javax_microedition_media_Manager_playTone0) {
#ifdef TRIMUI_BRICK
    int note=KNI_GetParameterAsInt(1);
    int duration=KNI_GetParameterAsInt(2);
    int volume=KNI_GetParameterAsInt(3);
    int frequency=(int)(440.0*pow(2.0,(note-69)/12.0)+0.5);
    KNI_ReturnBoolean(trimui_sdl_tone(frequency,duration,volume));
#else
    KNI_ReturnBoolean(KNI_TRUE);
#endif
}
