#ifndef _ATARI_H_
#define _ATARI_H_

/* The path most recently picked with atari_file_request, consumed by
 * sdl_load_file; NULL once used or if the user cancelled */
extern char *atari_file_request_retval;

int atari_aes_available(void);
char *atari_file_request(const char *title);
void atari_poll(void);
int atari_sstate_dialog(int mode);
void atari_idle(int ms);
void atari_palette_load(const char *program);
void atari_gem_exit(void);

/* Asked by the SDL front end, which only the Mac's test net still builds
 * (test/host.c stands in for atari.c) */
int atari_gem_driver(void);
int atari_save_png(SDL_Surface *surface, const char *filename);

#endif
