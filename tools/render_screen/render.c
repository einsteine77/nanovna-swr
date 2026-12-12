/* Host render of the real swr_mode.c drawing code into a 320x240 framebuffer.
 * Build and run with tools/render_screen/render.sh from the repo root. Sample data: 2 m antenna. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#define LCD_WIDTH 320
#define LCD_HEIGHT 240
typedef uint32_t freq_t;
#define FONT_START_CHAR 0x16
#include "font6x10.c"
#define FONT_WIDTH 6
#define FONT_GET_HEIGHT 10
#define FONT_STR_WIDTH(n) ((n)*FONT_WIDTH)
#define FONT_STR_HEIGHT 11
#define FONT_GET_DATA(ch) (&x6x10_bits[(ch-FONT_START_CHAR)*FONT_GET_HEIGHT])
#define FONT_GET_WIDTH(ch) (8-(x6x10_bits[(ch-FONT_START_CHAR)*FONT_GET_HEIGHT]&0x7))
enum { LCD_BG_COLOR=0, LCD_FG_COLOR, LCD_GRID_COLOR, LCD_MENU_COLOR, LCD_MENU_TEXT_COLOR, LCD_MENU_ACTIVE_COLOR,
  LCD_TRACE_1_COLOR, LCD_TRACE_2_COLOR, LCD_TRACE_3_COLOR, LCD_TRACE_4_COLOR, LCD_TRACE_5_COLOR, NCOL };
static const uint32_t pal[NCOL] = {0x000000,0xFFFFFF,0x808080,0xE6E6E6,0x000000,0xD2D2D2,0xFFFF00,0x00FFFF,0x00FF00,0xFF00FF,0xFF0000};
static uint32_t fb[LCD_HEIGHT][LCD_WIDTH], fg, bg;
static void px(int x,int y,uint32_t c){ if(x>=0&&y>=0&&x<LCD_WIDTH&&y<LCD_HEIGHT) fb[y][x]=c; }
void lcd_set_foreground(uint16_t i){fg=pal[i];} void lcd_set_background(uint16_t i){bg=pal[i];}
void lcd_set_colors(uint16_t f,uint16_t b){fg=pal[f];bg=pal[b];}
void lcd_fill(int x,int y,int w,int h){for(int j=0;j<h;j++)for(int i=0;i<w;i++)px(x+i,y+j,bg);}
void lcd_clear_screen(void){lcd_fill(0,0,LCD_WIDTH,LCD_HEIGHT);}
void lcd_line(int x0,int y0,int x1,int y1){ /* same Bresenham as lcd.c */
  if (x1 < x0) { int t=x0;x0=x1;x1=t; t=y0;y0=y1;y1=t; }
  int dx =-(x1 - x0), sx = 1; int dy = (y1 - y0), sy = 1; if (dy < 0) {dy = -dy; sy = -1;}
  int err = -((dx + dy) < 0 ? dx : dy) / 2;
  while (1) { px(x0,y0,fg); if (x0 == x1 && y0 == y1) return; int e2 = err;
    if (e2 > dx) { err-= dy; x0+= sx; } if (e2 < dy) { err-= dx; y0+= sy; } }
}
static int drawchar_size(uint8_t ch,int x,int y,int size){
  const uint8_t *b=FONT_GET_DATA(ch); int w=FONT_GET_WIDTH(ch);
  for(int c=0;c<FONT_GET_HEIGHT;c++){ uint8_t bits=b[c]; for(int r=0;r<w;r++,bits<<=1)
    for(int i=0;i<size;i++)for(int j=0;j<size;j++) px(x+r*size+j,y+c*size+i,(bits&0x80)?fg:bg);}
  return w*size;
}
int lcd_drawstring_size(const char*s,int x,int y,uint8_t size){while(*s)x+=drawchar_size(*s++,x,y,size);return x;}
int lcd_printf(int x,int y,const char*fmt,...){char b[96];va_list a;va_start(a,fmt);int n=vsnprintf(b,sizeof b,fmt,a);va_end(a);lcd_drawstring_size(b,x,y,1);return n;}
#define lcd_drawstring lcd_printf
int plot_printf(char*s,int n,const char*fmt,...){va_list a;va_start(a,fmt);int r=vsnprintf(s,n,fmt,a);va_end(a);return r;}
/* VNA state */
float measured[2][101][2]; uint16_t sweep_points=101; uint16_t cal_status;
#define CALSTAT_APPLY (1<<8)
static freq_t f_start=144000000, f_stop=148000000;
enum {ST_START, ST_STOP};
freq_t get_sweep_frequency(int t){return t==ST_START?f_start:f_stop;}
freq_t getFrequency(uint16_t i){return f_start+(uint64_t)(f_stop-f_start)*i/(sweep_points-1);}
struct { uint8_t _swr_band, _swr_scale; } config = {11, 0};
/* stubs for things swr_mode.c references but the screen draw does not use */
enum {UI_NORMAL, UI_MENU, UI_KEYPAD, UI_SWR}; static uint8_t ui_mode;
#define AREA_WIDTH_NORMAL 0
#define AREA_HEIGHT_NORMAL 0
#define REDRAW_ALL 0
#define EVT_BUTTON_SINGLE_CLICK 1
#define EVT_BUTTON_DOWN_LONG 4
#define EVT_UP 0x10
#define EVT_DOWN 0x20
enum {CAL_LOAD, CAL_OPEN, CAL_SHORT}; enum {KM_START, KM_STOP};
static void set_area_size(int w,int h){(void)w;(void)h;} static void request_to_redraw(int r){(void)r;}
static int config_save(void){return 0;} static void set_sweep_points(int n){sweep_points=n;}
static void set_sweep_frequency(int t,freq_t f){if(t==ST_START)f_start=f;else f_stop=f;}
static void cal_collect(int t){(void)t;} static void cal_done(void){} static int caldata_save(int i){(void)i;return 0;}
static int caldata_recall(int i){(void)i;return 0;} static void chThdSleepMilliseconds(int m){(void)m;}
static void ui_mode_keypad(int m){(void)m;} static uint16_t btn_wait_release(void){return 0;} static void touch_wait_release(void){}
#include "swr_logic.c"
#include "vna_modules/swr_mode.c"
int main(int argc,char**argv){
  /* sample 2 m vertical: resonant near 146.2 MHz */
  for(int i=0;i<101;i++){ double f=getFrequency(i)/1e6; double s=1.12+0.161*(f-146.2)*(f-146.2);
    double g=(s-1)/(s+1); measured[0][i][0]=(float)(g*cos(0.6*(f-146.2))); measured[0][i][1]=(float)(g*sin(0.6*(f-146.2))); }
  cal_status=CALSTAT_APPLY;
  swr_draw_main();
  FILE*o=fopen(argv[1],"wb"); fprintf(o,"P6\n%d %d\n255\n",LCD_WIDTH,LCD_HEIGHT);
  for(int y=0;y<LCD_HEIGHT;y++)for(int x=0;x<LCD_WIDTH;x++){uint32_t c=fb[y][x];fputc(c>>16,o);fputc((c>>8)&255,o);fputc(c&255,o);}
  fclose(o); return 0;
}
