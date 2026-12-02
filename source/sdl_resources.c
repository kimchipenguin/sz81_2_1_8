/* sz81 Copyright (C) 2007-2011 Thunor <thunorsif@hotmail.com>
 * 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

/* Includes */
#include "sdl_engine.h"

/* Defines */
/* Icon bitmap offsets that must be multiplied by video.scale */
#define ICON_EXIT_X 0
#define ICON_EXIT_Y 0
#define ICON_RESET_X 16
#define ICON_RESET_Y 0
#define ICON_DONTHIDE_X 32
#define ICON_DONTHIDE_Y 0
#define ICON_AUTOHIDE_X 48
#define ICON_AUTOHIDE_Y 0
#define ICON_STICKYSHIFT_X 64
#define ICON_STICKYSHIFT_Y 0
#define ICON_TOGGLESHIFT_X 80
#define ICON_TOGGLESHIFT_Y 0
#define ICON_NOTINVERSE_X 96
#define ICON_NOTINVERSE_Y 0
#define ICON_INVERSE_X 112
#define ICON_INVERSE_Y 0
#define ICON_ALPHA_DN_X 128
#define ICON_ALPHA_DN_Y 0
#define ICON_ALPHA_UP_X 144
#define ICON_ALPHA_UP_Y 0
#define ICON_SSTATE_SAVE_X 160
#define ICON_SSTATE_SAVE_Y 0
#define ICON_SSTATE_LOAD_X 176
#define ICON_SSTATE_LOAD_Y 0
#define ICON_LDFILE_X 192
#define ICON_LDFILE_Y 0
#define ICON_RUNOPTS_X 208
#define ICON_RUNOPTS_Y 0



/* Function prototypes */


/***************************************************************************
 * Fonts Initialise                                                        *
 ***************************************************************************/
/* This can be called multiple times and it is if the resolution is switched.
 * 
 * On exit: returns TRUE on error
 *          else FALSE */

int fonts_init(void) {
	SDL_Surface *unconverted;
	struct bmpfont *ptrfont;
	char filename[256];
	int count;

	/* Free all existing scaled surfaces first */
	for (count = 0; count < MAX_FONTS; count++) {
		if (zx80font.scaled[count]) SDL_FreeSurface(zx80font.scaled[count]);
		if (zx81font.scaled[count]) SDL_FreeSurface(zx81font.scaled[count]);
		if (zx82font.scaled[count]) SDL_FreeSurface(zx82font.scaled[count]);
		zx80font.scaled[count] = NULL;
		zx81font.scaled[count] = NULL;
		zx82font.scaled[count] = NULL;
	}

	for (count = 0; count < 3; count++) {
		/* Load the original scale font images once */
		if (count == BMF_FONT_ZX80) {
			ptrfont = &zx80font;
		} else if (count == BMF_FONT_ZX81) {
			ptrfont = &zx81font;
		} else {
			ptrfont = &zx82font;
		}
		if (ptrfont->original == NULL) {
			strcpy(filename, PACKAGE_DATA_DIR);
			strcatdelimiter(filename);
			if (count == BMF_FONT_ZX80) {
				strcat(filename, IMG_ZX80_FONT);
			} else if (count == BMF_FONT_ZX81) {
				strcat(filename, IMG_ZX81_FONT);
			} else {
				strcat(filename, IMG_ZX82_FONT);
			}
			/* Load the bitmap */
			if ((unconverted = SDL_LoadBMP(filename)) == NULL) {
				fprintf(stderr, "%s: Cannot load font image %s: %s\n", __func__,
					filename, SDL_GetError ());
				return TRUE;
			}
			/* Convert the font surface to the same pixel
			 * format as the screen for fast blitting */
			ptrfont->original = SDL_DisplayFormat (unconverted);
			SDL_FreeSurface(unconverted);	/* Free the redundant surface */
			if (ptrfont->original == NULL) {
				fprintf(stderr, "%s: Cannot create surface: %s\n", __func__,
					SDL_GetError ());
				return TRUE;
			}
			/* Set the transparent colour */
			if (SDL_SetColorKey (ptrfont->original, SDL_SRCCOLORKEY,
				SDL_MapRGB(video.screen->format, colours.colour_key >> 16 & 0xff,
				colours.colour_key >> 8 & 0xff, colours.colour_key & 0xff)) < 0) {
				fprintf(stderr, "%s: Cannot set surface colour key: %s\n", __func__,
					SDL_GetError ());
				return TRUE;
			}
		}

		/* Create an RGB surface to accommodate the scaled font */
		ptrfont->scaled[0] = SDL_CreateRGBSurface(SDL_SWSURFACE,
			ptrfont->original->w * video.scale, ptrfont->original->h * video.scale,
			video.screen->format->BitsPerPixel,
			video.screen->format->Rmask, video.screen->format->Gmask,
			video.screen->format->Bmask, video.screen->format->Amask);
		if (ptrfont->scaled[0] == NULL) {
			fprintf(stderr, "%s: Cannot create RGB surface: %s\n", __func__,
				SDL_GetError ());
			return TRUE;
		}
		/* Set the transparent colour */
		if (SDL_SetColorKey (ptrfont->scaled[0], SDL_SRCCOLORKEY,
			SDL_MapRGB(video.screen->format, colours.colour_key >> 16 & 0xff,
			colours.colour_key >> 8 & 0xff, colours.colour_key & 0xff)) < 0) {
			fprintf(stderr, "%s: Cannot set surface colour key: %s\n", __func__,
				SDL_GetError ());
			return TRUE;
		}

		/* Now scale the font into the new surface */
		scale_surface(ptrfont->original, ptrfont->scaled[0]);

		/* scaled[0] fg_colour for each font is the same as the original */
		ptrfont->fg_colour[0] = colours.bmf_fg_default;
	}

	#ifdef SDL_DEBUG_FONTS
		printf("zx80font.original=%p\n", zx80font.original);
		for (count = 0; count < MAX_FONTS; count++) {
			printf("  zx80font.scaled[%i]=%p\n", count, zx80font.scaled[count]);
		}
		printf("zx81font.original=%p\n", zx81font.original);
		for (count = 0; count < MAX_FONTS; count++) {
			printf("  zx81font.scaled[%i]=%p\n", count, zx81font.scaled[count]);
		}
		printf("zx82font.original=%p\n", zx82font.original);
		for (count = 0; count < MAX_FONTS; count++) {
			printf("  zx82font.scaled[%i]=%p\n", count, zx82font.scaled[count]);
		}
	#endif

	return FALSE;
}

/***************************************************************************
 * Virtual Keyboard Initialise                                             *
 ***************************************************************************/
/* This can be called multiple times and it is if the resolution is switched.
 * 
 * It now loads both vkeybs if they haven't already been loaded and then
 * creates the relevant scaled-up version depending on which machine is
 * currently being emulated.
 * 
 * On exit: returns TRUE on error
 *          else FALSE */

int vkeyb_init(void) {
	SDL_Surface *unconverted, *original;
	char filename[256];
	int count;

	/* Free any existing scaled surface first */
	if (vkeyb.scaled) SDL_FreeSurface(vkeyb.scaled);

	for (count = 0; count < 2; count++) {
		if ((count == 0 && vkeyb.zx80original == NULL) || 
			(count == 1 && vkeyb.zx81original == NULL)) {
			/* Prepare the relevant filename */
			if (count == 0) {
				strcpy(filename, PACKAGE_DATA_DIR);
				strcatdelimiter(filename);
				strcat(filename, IMG_ZX80_KYBD);
			} else {
				strcpy(filename, PACKAGE_DATA_DIR);
				strcatdelimiter(filename);
				strcat(filename, IMG_ZX81_KYBD);
			}
			/* Load the bitmap */
			if ((unconverted = SDL_LoadBMP(filename)) == NULL) {
				fprintf(stderr, "%s: Cannot load keyboard image %s: %s\n", 
					__func__, filename, SDL_GetError ());
				return TRUE;
			}
			/* Convert the keyboard surface to the same pixel
			 * format as the screen for fast blitting */
			if (count == 0) {
				vkeyb.zx80original = SDL_DisplayFormat(unconverted);
			} else {
				vkeyb.zx81original = SDL_DisplayFormat(unconverted);
			}
			SDL_FreeSurface(unconverted);	/* Free the redundant surface */
			/* Check the result of SDL_DisplayFormat */
			if ((count == 0 && vkeyb.zx80original == NULL) || 
				(count == 1 && vkeyb.zx81original == NULL)) {
				fprintf(stderr, "%s: Cannot create surface: %s\n", __func__,
					SDL_GetError ());
				return TRUE;
			}
		}
	}

	/* Initialise a pointer to the relevant original surface */
	if (*sdl_emulator.model == MODEL_ZX80) {
		original = vkeyb.zx80original;
	} else {
		original = vkeyb.zx81original;
	}

	/* Create an RGB surface to accommodate the scaled keyboard */
	vkeyb.scaled = SDL_CreateRGBSurface(SDL_SWSURFACE, 
		original->w * video.scale, original->h * video.scale, 
		video.screen->format->BitsPerPixel,
		video.screen->format->Rmask, video.screen->format->Gmask,
		video.screen->format->Bmask, video.screen->format->Amask);
	if (vkeyb.scaled == NULL) {
		fprintf(stderr, "%s: Cannot create RGB surface: %s\n", __func__,
			SDL_GetError ());
		return TRUE;
	}

	/* Now scale the keyboard into the new surface */
	scale_surface(original, vkeyb.scaled);

	/* Apply some alpha to the entire surface if required */
	if (vkeyb.alpha < SDL_ALPHA_OPAQUE)
		if (vkeyb_alpha_apply()) return TRUE;

	/* Set-up the virtual keyboard's screen offset */
	vkeyb.xoffset = (video.xres - vkeyb.scaled->w) / 2;
	vkeyb.yoffset = (video.yres - vkeyb.scaled->h) / 2;

	return FALSE;
}

/***************************************************************************
 * Virtual Keyboard Alpha Apply                                            *
 ***************************************************************************/
/* On exit: returns TRUE on error
 *          else FALSE */

int vkeyb_alpha_apply(void) {
	int retval = FALSE;
	
	if ((SDL_SetAlpha(vkeyb.scaled, SDL_SRCALPHA, vkeyb.alpha)) < 0) {
		fprintf(stderr, "%s: Cannot set surface alpha: %s\n", __func__, 
			SDL_GetError());
		retval = TRUE;
	}

	return retval;
}

/***************************************************************************
 * sz81 Icons Initialise                                                   *
 ***************************************************************************/
/* This can be called multiple times and it is if the resolution is switched.
 * 
 * On exit: returns TRUE on error
 *          else FALSE */

int sz81icons_init(void) {
	SDL_Surface *unconverted;
	char filename[256];

	/* Free any existing scaled surface first */
	if (sz81icons.scaled) SDL_FreeSurface(sz81icons.scaled);

	/* Load the original scale icons once */
	if (sz81icons.original == NULL) {
		strcpy(filename, PACKAGE_DATA_DIR);
		strcatdelimiter(filename);
		strcat(filename, IMG_SZ81_ICONS);
		/* Load the bitmap */
		if ((unconverted = SDL_LoadBMP(filename)) == NULL) {
			fprintf(stderr, "%s: Cannot load icons image %s: %s\n", __func__,
				filename, SDL_GetError ());
			return TRUE;
		}
		/* Convert the icons surface to the same pixel
		 * format as the screen for fast blitting */
		sz81icons.original = SDL_DisplayFormat (unconverted);
		SDL_FreeSurface(unconverted);	/* Free the redundant surface */
		if (sz81icons.original == NULL) {
			fprintf(stderr, "%s: Cannot create surface: %s\n", __func__,
				SDL_GetError ());
			return TRUE;
		}
	}
	
	/* Create an RGB surface to accommodate the scaled icons */
	sz81icons.scaled = SDL_CreateRGBSurface(SDL_SWSURFACE, sz81icons.original->w * video.scale,
		sz81icons.original->h * video.scale, video.screen->format->BitsPerPixel,
		video.screen->format->Rmask, video.screen->format->Gmask,
		video.screen->format->Bmask, video.screen->format->Amask);
	if (sz81icons.scaled == NULL) {
		fprintf(stderr, "%s: Cannot create RGB surface: %s\n", __func__,
			SDL_GetError ());
		return TRUE;
	}

	/* Now scale the icons into the new surface */
	scale_surface(sz81icons.original, sz81icons.scaled);

	return FALSE;
}

/***************************************************************************
 * Control Bar Initialise                                                  *
 ***************************************************************************/
/* This can be called multiple times and it is if the resolution is switched.
 * 
 * On exit: returns TRUE on error
 *          else FALSE */

int control_bar_init(void) {
	SDL_Rect srcrect, dstrect;
	Uint32 colour;
	int count;

	/* Free any existing scaled surface first */
	if (control_bar.scaled) SDL_FreeSurface(control_bar.scaled);

 	/* Create an RGB surface to accommodate a scaled control bar */
	control_bar.scaled = SDL_CreateRGBSurface(SDL_SWSURFACE,
		256 * video.scale, 18 * video.scale, video.screen->format->BitsPerPixel,
		video.screen->format->Rmask, video.screen->format->Gmask,
		video.screen->format->Bmask, video.screen->format->Amask);
	if (control_bar.scaled == NULL) {
		fprintf(stderr, "%s: Cannot create RGB surface: %s\n", __func__,
			SDL_GetError ());
		return TRUE;
	}
	/* Set the transparent colour */
	if (SDL_SetColorKey (control_bar.scaled, SDL_SRCCOLORKEY,
		SDL_MapRGB(video.screen->format, colours.colour_key >> 16 & 0xff,
		colours.colour_key >> 8 & 0xff, colours.colour_key & 0xff)) < 0) {
		fprintf(stderr, "%s: Cannot set surface colour key: %s\n", __func__, SDL_GetError ());
		return TRUE;
	}
	/* Fill it with the colour key */
	if (SDL_FillRect(control_bar.scaled, NULL, SDL_MapRGB(video.screen->format,
		colours.colour_key >> 16 & 0xff, colours.colour_key >> 8 & 0xff,
		colours.colour_key & 0xff)) < 0) {
		fprintf(stderr, "%s: FillRect error: %s\n", __func__, SDL_GetError ());
		return TRUE;
	}
	/* Create outlines for the icons */
	colour = 0x000000;
	dstrect.x = dstrect.y = 0; dstrect.w = dstrect.h = 18 * video.scale;
	for (count = 0; count < 4; count++) {
		/* 17 and not 18 is used below because the outlines overlap */
		if (count == 1) {
			dstrect.x += 17 * 2 * video.scale;
		} else if (count == 2) {
			dstrect.x += 17 * 2 * video.scale;
			dstrect.w = 17 * 5 * video.scale + video.scale;
		} else if (count == 3) {
			dstrect.x += 17 * 6 * video.scale;
			dstrect.w = (17 * 3 + 18) * video.scale;
		}
		if (SDL_FillRect(control_bar.scaled, &dstrect, SDL_MapRGB(video.screen->format,
			colour >> 16 & 0xff, colour >> 8 & 0xff, colour & 0xff)) < 0) {
			fprintf(stderr, "%s: FillRect error: %s\n", __func__, SDL_GetError ());
			return TRUE;
		}
	}
	/* Blit the icons */
	srcrect.w = srcrect.h = dstrect.w = dstrect.h = 16 * video.scale;
	dstrect.y = video.scale;
	for (count = 0; count < 11; count++) {
		if (count == 0) {
			/* Exit */
			srcrect.x = ICON_EXIT_X * video.scale; srcrect.y = ICON_EXIT_Y * video.scale;
			dstrect.x = video.scale;
		} else if (count == 1) {
			/* Reset */
			srcrect.x = ICON_RESET_X * video.scale; srcrect.y = ICON_RESET_Y * video.scale;
			dstrect.x = video.scale + 17 * 2 * video.scale; 
		} else if (count == 2) {
			/* Autohide */
			if (vkeyb.autohide) {
				srcrect.x = ICON_AUTOHIDE_X * video.scale; srcrect.y = ICON_AUTOHIDE_Y * video.scale;
			} else {
				srcrect.x = ICON_DONTHIDE_X * video.scale; srcrect.y = ICON_DONTHIDE_Y * video.scale;
			}
			dstrect.x = video.scale + 17 * 4 * video.scale; 
		} else if (count == 3) {
			/* Shift type */
			if (vkeyb.toggle_shift) {
				srcrect.x = ICON_TOGGLESHIFT_X * video.scale; srcrect.y = ICON_TOGGLESHIFT_Y * video.scale;
			} else {
				srcrect.x = ICON_STICKYSHIFT_X * video.scale; srcrect.y = ICON_STICKYSHIFT_Y * video.scale;
			}
			dstrect.x = video.scale + 17 * 5 * video.scale; 
		} else if (count == 4) {
			/* Alpha down */
			srcrect.x = ICON_ALPHA_DN_X * video.scale; srcrect.y = ICON_ALPHA_DN_Y * video.scale;
			dstrect.x = video.scale + 17 * 6 * video.scale; 
		} else if (count == 5) {
			/* Alpha up */
			srcrect.x = ICON_ALPHA_UP_X * video.scale; srcrect.y = ICON_ALPHA_UP_Y * video.scale;
			dstrect.x = video.scale + 17 * 7 * video.scale; 
		} else if (count == 6) {
			/* Inverse screen */
			if (sdl_emulator.invert) {
				srcrect.x = ICON_INVERSE_X * video.scale; srcrect.y = ICON_INVERSE_Y * video.scale;
			} else {
				srcrect.x = ICON_NOTINVERSE_X * video.scale; srcrect.y = ICON_NOTINVERSE_Y * video.scale;
			}
			dstrect.x = video.scale + 17 * 8 * video.scale; 
		} else if (count == 7) {
			/* Save state */
			srcrect.x = ICON_SSTATE_SAVE_X * video.scale; srcrect.y = ICON_SSTATE_SAVE_Y * video.scale;
			dstrect.x = video.scale + 17 * 10 * video.scale; 
		} else if (count == 8) {
			/* Load state */
			srcrect.x = ICON_SSTATE_LOAD_X * video.scale; srcrect.y = ICON_SSTATE_LOAD_Y * video.scale;
			dstrect.x = video.scale + 17 * 11 * video.scale; 
		} else if (count == 9) {
			/* Load file */
			srcrect.x = ICON_LDFILE_X * video.scale; srcrect.y = ICON_LDFILE_Y * video.scale;
			dstrect.x = video.scale + 17 * 12 * video.scale; 
		} else if (count == 10) {
			/* Runtime options */
			srcrect.x = ICON_RUNOPTS_X * video.scale; srcrect.y = ICON_RUNOPTS_Y * video.scale;
			dstrect.x = video.scale + 17 * 13 * video.scale; 
		}
		if (SDL_BlitSurface (sz81icons.scaled, &srcrect, control_bar.scaled, &dstrect) < 0) {
			fprintf(stderr, "%s: BlitSurface error: %s\n", __func__, SDL_GetError ());
			return TRUE;
		}
	}

	/* Set-up the control bar's screen offset */
	control_bar.xoffset = (video.xres - control_bar.scaled->w) / 2;
	if (control_bar.xoffset < 0) control_bar.xoffset = 0;
	control_bar.yoffset = sdl_emulator.yoffset - 19 * video.scale;
	if (control_bar.yoffset < 0) control_bar.yoffset = 0;

	return FALSE;
}

/***************************************************************************
 * Notification Show                                                       *
 ***************************************************************************/
/* This manages the construction, destruction and rendering of a notification.
 * It'll pop-up over everything in the middle of the screen in a way that
 * doesn't interfere with the currently active component before timing-out.
 * 
 * If a new notification is to be shown when there's already an existing one
 * that is yet to timeout, then the existing one is overwritten and this
 * behaviour is useful for [re]displaying changing values such as when the
 * user is pressing the volume up or down control. It gives the impression
 * that it's the same notification when in fact it's a series of different
 * ones.
 * 
 * struct Notification {
 *     char title[33];    The title bar text
 *     char text[33];     A single line message
 *     int timeout;       In ms (see defines in sdl_resources.h)
 * };
 * 
 * On entry: funcid = NOTIFICATION_SHOW with notification pointing to a
 *                        filled notification struct that will be copied
 *                        and stored internally here i.e. the original
 *                        can be destroyed afterwards
 *           funcid = NOTIFICATION_SHOW with notification = NULL to show
 *                        an existing notification (this is only used by
 *                        the system when rendering)
 *           funcid = NOTIFICATION_KILL to kill an existing notification
 *                        (there's really not much use for this if the
 *                        timeouts are sensibly quick, and in fact it
 *                        hasn't been used yet) */

int notification_show(int funcid, struct Notification *notification) {
	Uint32 fg_colour, bg_colour, fg_colourRGB, bg_colourRGB;
	int window_x, window_y, window_w, window_h;
	static struct Notification the_nfn;
	SDL_Surface *renderedtext;
	static Uint32 last_time;
	static int init = TRUE;
	SDL_Rect dstrect;
	int count;

	if (init) {
		init = FALSE; the_nfn.title[0] = 0;
		the_nfn.text[0] = 0; the_nfn.timeout = 0;
	}

	if (funcid == NOTIFICATION_SHOW && notification != NULL) {

		/* Initialise a new notification / overwrite an existing one */
		the_nfn = *notification; last_time = SDL_GetTicks();

	} else if (funcid == NOTIFICATION_ACTIVE) {

		/* Is one waiting to be shown or to expire? */
		return the_nfn.timeout > 0;

	} else if (funcid == NOTIFICATION_KILL) {

		/* Kill an existing notification */
		the_nfn.timeout = 0;

	} else if (funcid == NOTIFICATION_SHOW && notification == NULL) {

		/* Show an existing notification */
		if (the_nfn.timeout > 0) {

			/* Prepare the colours we shall be using (these remain unchanged
			 * throughout) */
			if (!sdl_emulator.invert) {
				fg_colourRGB = SDL_MapRGB(video.screen->format, 
					colours.emu_fg >> 16 & 0xff, colours.emu_fg >> 8 & 0xff,
					colours.emu_fg & 0xff);
				bg_colourRGB = SDL_MapRGB(video.screen->format, 
					colours.emu_bg >> 16 & 0xff, colours.emu_bg >> 8 & 0xff,
					colours.emu_bg & 0xff);
				fg_colour = colours.emu_fg; bg_colour = colours.emu_bg;
			} else {
				fg_colourRGB = SDL_MapRGB(video.screen->format, 
					colours.emu_bg >> 16 & 0xff, colours.emu_bg >> 8 & 0xff,
					colours.emu_bg & 0xff);
				bg_colourRGB = SDL_MapRGB(video.screen->format,
					colours.emu_fg >> 16 & 0xff, colours.emu_fg >> 8 & 0xff,
					colours.emu_fg & 0xff);
				fg_colour = colours.emu_bg; bg_colour = colours.emu_fg;
			}

			/* window_x/y/w/h will be the reference coords of the window
			 * that everything else will be relative to */
			if (strlen(the_nfn.title) > strlen(the_nfn.text)) {
				window_w = (strlen(the_nfn.title) + 2) * 8 * video.scale;
			} else {
				window_w = (strlen(the_nfn.text) + 2) * 8 * video.scale;
			}
			window_h = 4.5 * 8 * video.scale;
			window_x = video.screen->w / 2 - (window_w + 8 * video.scale) / 2;
			window_y = video.screen->h / 2 - (window_h + 8 * video.scale) / 2;

			/* Draw the window background */
			dstrect.x = window_x; dstrect.y = window_y; 
			dstrect.w = window_w; dstrect.h = window_h; 
			if (SDL_FillRect(video.screen, &dstrect, fg_colourRGB) < 0) {
				fprintf(stderr, "%s: FillRect error: %s\n", __func__, 
					SDL_GetError ());
				exit(1);
			}

			/* Write the title in the centre of the title bar */
			renderedtext = BMF_RenderText(BMF_FONT_ZX82, the_nfn.title, 
				bg_colour, fg_colour);
			dstrect.x = window_x + window_w / 2 - renderedtext->w / 2;
			dstrect.y = window_y;
			dstrect.w = renderedtext->w; dstrect.h = renderedtext->h;
			if (SDL_BlitSurface (renderedtext, NULL, video.screen, &dstrect) < 0) {
				fprintf(stderr, "%s: BlitSurface error: %s\n", __func__,
					SDL_GetError ());
				exit(1);
			}
			SDL_FreeSurface(renderedtext);

			/* Draw the window interior */
			dstrect.x = window_x + 4 * video.scale; 
			dstrect.y = window_y + 8 * video.scale;
			dstrect.w = window_w - 8 * video.scale; 
			dstrect.h = window_h - 1.5 * 8 * video.scale; 
			if (SDL_FillRect(video.screen, &dstrect, bg_colourRGB) < 0) {
				fprintf(stderr, "%s: FillRect error: %s\n", __func__, 
					SDL_GetError ());
				exit(1);
			}

			/* Write the text left justified */
			renderedtext = BMF_RenderText(BMF_FONT_ZX82, the_nfn.text,
				fg_colour, bg_colour);
			dstrect.x = window_x + 8 * video.scale; 
			dstrect.y = window_y + 2 * 8 * video.scale;
			dstrect.w = renderedtext->w; dstrect.h = renderedtext->h;
			if (SDL_BlitSurface (renderedtext, NULL, video.screen, &dstrect) < 0) {
				fprintf(stderr, "%s: BlitSurface error: %s\n", __func__, 
					SDL_GetError ());
				exit(1);
			}
			SDL_FreeSurface(renderedtext);

			/* Draw the right-hand and bottom shadows */
			for (count = 0; count < 2; count++) {
				/* I want to document some odd behaviour that I experienced here
				 * on my GP2X using the GPH SDK, but not anything else:
				 * Originally window_x/y/w/h was an SDL_Rect winrect and I found 
				 * that at this point winrect.y was 98 and after this 'if' 
				 * statement it would become 0! It doesn't make any sense at all 
				 * as only dstrect is being written to and I found a way to fix 
				 * this issue by moving SDL_Rect winrect out of this function to 
				 * the top of this file. I decided to simply not use an SDL_Rect
				 * to store data and replaced it with four integers instead.
				 * Since I've only experienced this with the GPH SDK I'm expecting
				 * that there's an issue with that and not anything else */
				if (count == 0) {
					dstrect.x = window_x + window_w;
					dstrect.y = window_y + 8 * video.scale;
					dstrect.w = 8 * video.scale;
					dstrect.h = window_h;
				} else {
					dstrect.x = window_x + 8 * video.scale;
					dstrect.y = window_y + window_h;
					dstrect.w = window_w - 8 * video.scale;
					dstrect.h = 8 * video.scale;
				}
				draw_shadow(dstrect, 64);	/* 25% */
			}

			/* Decrement the timeout */			
			the_nfn.timeout -= SDL_GetTicks() - last_time;
			last_time = SDL_GetTicks();

		}
	}

	return 0;
}

