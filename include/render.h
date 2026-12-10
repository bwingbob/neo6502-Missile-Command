/* render.h - static scene, status, aim, and frame rendering (Phases 3/6). */

#ifndef RENDER_H
#define RENDER_H

#include "game.h"

void render_load_bank(void);       /* .bsc gload "graphics.gfx"        */
void render_init_sprites(void);    /* .bsc Init.Sprites                */
void render_apply_wave_colors(void); /* arcade-style palette per 2 waves */
uint8_t render_text_colour(void);  /* readable ink for the current bg   */
void render_draw_background(void); /* .bsc Draw.Background             */
void render_draw_ridge(int16_t x1, int16_t x2); /* .bsc Draw.Ridge     */
void render_draw_city(uint8_t i);  /* .bsc Draw.City                   */
void render_refresh_cities(void);  /* .bsc Refresh.Cities              */
void render_draw_base(uint8_t damaged); /* .bsc Draw.Base              */
void render_mound_repaint(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
void render_draw_status(void);     /* .bsc Draw.Status                 */
void render_draw_ammo_dots(void);  /* .bsc Draw.Ammo.Dots              */
void render_draw_aim(void);        /* .bsc Draw.Aim                    */
void render_draw_enemy_trail(uint8_t n); /* .bsc Draw.Enemy.Trail      */
void render_blast_fill(int16_t x, int16_t y, int16_t radius,
                       uint8_t colour);  /* arcade blast disc fill     */
void render_begin_playfield(void); /* .bsc Begin.Playfield             */
void render_draw_trail_segment(int16_t xa, int16_t ya,
                               int16_t xb, int16_t yb, uint8_t c);
void render_draw_explosion(uint8_t n); /* .bsc Draw.Explosion (5b)     */
void render_frame(void);           /* .bsc Draw.Frame                  */
void render_redraw_dynamic(void);  /* .bsc Redraw.Dynamic              */

#endif /* RENDER_H */
