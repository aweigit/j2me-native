# The frontend uses the firmware SDL2 and the 3D helpers use firmware EGL/GLES.
export PHONEME_DEVICE=mini
export LD_LIBRARY_PATH="/customer/lib:/config/lib:/usr/miyoo/lib:/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
