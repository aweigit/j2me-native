/* TrimUI SDL2 bridge. SDL owns all device access in the AArch64 frontend. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <gxj_screen_buffer.h>
#include <fbport_export.h>
#include <trimui_bridge.h>
#include <pm_frame_pacer.h>

gxj_screen_buffer gxj_system_screen_buffer;
static PMFrame *frame;
static int keyboard_fd = -1, audio_fd = -1;
static PMFramePacer pacer;

int getKeyboardFd(void) { return keyboard_fd; }
int getMouseFd(void) { return -1; }
void connectFrameBuffer(void) {
    const char *path = getenv("PHONEME_FRAME_FILE");
    const char *key = getenv("PHONEME_INPUT_FD");
    const char *audio = getenv("PHONEME_AUDIO_FD");
    struct stat st;
    int fd;
    if (!path || !key || !audio) {
        fprintf(stderr, "Start phoneME with bin/phoneme-sdl.\n"); exit(1);
    }
    fd = open(path, O_RDWR);
    if (fd < 0 || fstat(fd, &st) || st.st_size != sizeof(PMFrame)) {
        perror("SDL frame file"); exit(1);
    }
    frame = mmap(NULL, sizeof(PMFrame), PROT_READ|PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (frame == MAP_FAILED || frame->magic != PM_MAGIC) {
        fprintf(stderr, "Invalid SDL bridge\n"); exit(1);
    }
    keyboard_fd = atoi(key); audio_fd = atoi(audio);
    fcntl(keyboard_fd, F_SETFL, O_NONBLOCK);
    {
        int fps=pm_frame_limit_parse(getenv("PHONEME_FPS"));
        pm_frame_pacer_init(&pacer,fps);
        fprintf(stderr,"MIDP_FRAME_LIMIT fps=%d\n",fps);
    }
    fprintf(stderr, "phoneME: SDL2 bridge connected\n");
}
void initScreenBuffer(int width, int height) {
    if (width <= 0 || height <= 0 || width > PM_MAX_WIDTH || height > PM_MAX_HEIGHT ||
        gxj_init_screen_buffer(width, height) != ALL_OK) {
        fprintf(stderr, "Cannot allocate phoneME screen\n"); exit(1);
    }
}
void resizeScreenBuffer(int width, int height) {
    if (width <= 0 || height <= 0 || width > PM_MAX_WIDTH || height > PM_MAX_HEIGHT ||
        gxj_resize_screen_buffer(width, height) != ALL_OK) exit(1);
}
static void publish_screen(void) {
    unsigned w = gxj_system_screen_buffer.width;
    unsigned h = gxj_system_screen_buffer.height;
    if (!frame || !gxj_system_screen_buffer.pixelData || w > PM_MAX_WIDTH || h > PM_MAX_HEIGHT) return;
    /* Wait before taking the seqlock, so the frontend can still copy the
     * previous complete frame while the VM yields its CPU time. */
    pm_frame_pacer_wait(&pacer);
    __atomic_add_fetch(&frame->sequence, 1, __ATOMIC_ACQ_REL);
    frame->width = w; frame->height = h;
    memcpy(frame->pixels, gxj_system_screen_buffer.pixelData, w*h*sizeof(uint16_t));
    __atomic_add_fetch(&frame->sequence, 1, __ATOMIC_RELEASE);
}
void refreshScreenNormal(int x1,int y1,int x2,int y2) {
    (void)x1; (void)y1; (void)x2; (void)y2; publish_screen();
}
void refreshScreenRotated(int x1,int y1,int x2,int y2) {
    refreshScreenNormal(x1,y1,x2,y2);
}
void reverseScreenOrientation(void) { gxj_rotate_screen_buffer(KNI_FALSE); }
int getScreenX(int rotated) { (void)rotated; return 0; }
int getScreenY(int rotated) { (void)rotated; return 0; }
void clearScreen(void) {
    if (gxj_system_screen_buffer.pixelData) {
        memset(gxj_system_screen_buffer.pixelData,0,
            gxj_system_screen_buffer.width*gxj_system_screen_buffer.height*sizeof(uint16_t));
        publish_screen();
    }
}
void finalizeFrameBuffer(void) {
    if(frame && frame != MAP_FAILED) munmap(frame,sizeof(PMFrame));
    frame = NULL;
    pm_frame_pacer_init(&pacer,0);
    if(keyboard_fd>=0) close(keyboard_fd);
    if(audio_fd>=0) close(audio_fd);
    keyboard_fd = audio_fd = -1;
    gxj_free_screen_buffer();
}
int trimui_sdl_tone(int frequency, int duration_ms, int volume) {
    PMTone tone;
    if(audio_fd<0 || frequency<=0 || duration_ms<=0) return 0;
    tone.frequency=frequency; tone.duration_ms=duration_ms;
    tone.volume=volume<0?0:(volume>100?100:volume);
    return write(audio_fd,&tone,sizeof(tone))==sizeof(tone);
}
