#include <pebble.h>
#include "digits.h"


#if PBL_PLATFORM_APLITE
enum { MAX_WIDTH = 144, MAX_HEIGHT = 168 };
#else
enum { MAX_WIDTH = 260, MAX_HEIGHT = 260 };
#endif
enum { STRIDE = (MAX_WIDTH+7)/8 };
typedef struct { uint32_t paper, ink, shade; } Palette;
static const Palette palettes[] = {
  {0xffffaa, 0xaa5500, 0xffaa55}, {0xaaffff, 0x000055, 0x55aaaa},
  {0xffffff, 0x000000, 0xaaaaaa}, {0x000055, 0xffffaa, 0x5555aa},
};
static Window *window;
static Layer *screen;
static uint8_t shade[STRIDE * MAX_HEIGHT];
static int clock_format, date_format = 1, theme, shadow_mode;
typedef struct { int32_t lat, lon; } Location;
typedef struct { double east, north, up; } Sun;
static Location location;
static bool has_location;

// NOAA fractional-year approximation, with time and day of year in UTC.
static double sine(double radians) {
  return sin_lookup((int32_t)(radians * (TRIG_MAX_ANGLE / 6.283185307179586))) / (double)TRIG_MAX_RATIO;
}
static double cosine(double radians) {
  return sine(radians + 1.5707963267948966);
}
static int nearest(double value) {
  return (int)(value < 0 ? value-0.5 : value+0.5);
}
static Sun solar_position(time_t stamp) {
  struct tm *utc = gmtime(&stamp);
  if (!utc) return (Sun){0,0,-1};
  const double rad = 0.017453292519943295;
  int year = utc->tm_year+1900;
  int days = 365 + (year%4==0 && (year%100!=0 || year%400==0));
  double min = utc->tm_hour*60+utc->tm_min;
  double phase = (360*rad/days)*(utc->tm_yday+(min-720)/1440);
  double eq = 229.18*(0.000075+0.001868*cosine(phase)-0.032077*sine(phase)
                    -0.014615*cosine(2*phase)-0.040849*sine(2*phase));
  double dec = 0.006918-0.399912*cosine(phase)+0.070257*sine(phase)
               -0.006758*cosine(2*phase)+0.000907*sine(2*phase)
               -0.002697*cosine(3*phase)+0.001480*sine(3*phase);
  double angle = ((min+eq+location.lon/2500.0)/4-180)*rad;
  double lat = location.lat/10000.0*rad;
  return (Sun){-cosine(dec)*sine(angle),
    cosine(lat)*sine(dec)-sine(lat)*cosine(dec)*cosine(angle),
    sine(lat)*sine(dec)+cosine(lat)*cosine(dec)*cosine(angle)};
}
#if FIXTURE
static int hour_override = -1, minute_override;
#endif

static bool pixel(int digit, int x, int y) {
  return DIGITS[digit][y * (GLYPH_WIDTH / 8) + x / 8] & (0x80 >> (x % 8));
}

static void cast_run(int w, int h, int x, int y, int run, int dx, int dy) {
  int steps = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
  for (int step = 1; step <= steps; ++step) {
    int yy = y + dy*step/steps;
    if (yy < 0 || yy >= h) continue;
    int start = x + dx*step/steps;
    for (int xx = start; xx < start+run; ++xx)
      if (xx >= 0 && xx < w) shade[yy * STRIDE + xx/8] |= 1u << (xx%8);
  }
}

static void number(GContext *ctx, int value, int w, int h, int y, int glyph_w,
                   int glyph_h, int dx, int dy, bool projection) {
  int gap = 3;
  int left = (w - (2*glyph_w+gap))/2;
  for (int digit = 0; digit < 2; ++digit) {
    int value_digit = digit ? value%10 : value/10;
    for (int row=0; row<glyph_h; ++row) {
      int start=-1;
      for (int x=0; x<=glyph_w; ++x) {
        bool on = x<glyph_w && pixel(value_digit,x*GLYPH_WIDTH/glyph_w,row*GLYPH_HEIGHT/glyph_h);
        if (on && start<0) start=x;
        if (!on && start>=0) {
          if (projection) cast_run(w,h,left+start,y+row,x-start,dx,dy);
          else graphics_fill_rect(ctx,GRect(left+start,y+row,x-start,1),0,GCornerNone);
          start=-1;
        }
      }
    }
    left+=glyph_w+gap;
  }
}

static void text(GContext *ctx, const char *value, GRect box, GTextAlignment alignment) {
  graphics_draw_text(ctx,value,fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),box,
                     GTextOverflowModeTrailingEllipsis,alignment,NULL);
}

static void draw(Layer *layer, GContext *ctx) {
  GRect bounds=layer_get_bounds(layer);
  const int w=bounds.size.w,h=bounds.size.h;
  if (w>MAX_WIDTH || h>MAX_HEIGHT) return;
  const bool round=PBL_IF_ROUND_ELSE(true,false);
  const bool mono=PBL_IF_BW_ELSE(true,false);
  Palette colors=palettes[theme];
  if (mono) colors=theme==3 ? (Palette){0,0xffffff,0xffffff} : (Palette){0xffffff,0,0};
  graphics_context_set_fill_color(ctx,GColorFromHEX(colors.paper));
  graphics_fill_rect(ctx,bounds,0,GCornerNone);
  graphics_context_set_antialiased(ctx,false);

  time_t now=time(NULL);
  struct tm *local=localtime(&now);
  if (!local) return;
  int hour=local->tm_hour, minute=local->tm_min;
#if FIXTURE
  if (hour_override >= 0) { hour=hour_override; minute=minute_override; }
#endif
  bool use24=clock_format==2 || (clock_format==0 && clock_is_24h_style());
  int hour_display=use24 ? hour : (hour%12 ? hour%12 : 12);
  int glyph_h=h*(round ? 23 : 26)/100, glyph_w=glyph_h*GLYPH_WIDTH/GLYPH_HEIGHT;
  int y=h*(round ? 18 : 10)/100, lower=y+glyph_h+h*3/100;
  // A short shadow at local noon grows longer as it swings toward either edge.
  int phase=hour*60+minute-720;
  int dx=phase*w/3700;
  int dy=h/13+abs(phase)*h/11500;
  int footer=h*(round ? 77 : 86)/100;

  char date[24]="";
  if (date_format) {
    static const char *formats[]={"","%a %d %b","%Y-%m-%d","%m/%d/%Y","%d/%m/%Y"};
    strftime(date,sizeof(date),formats[date_format],local);
    for (char *ch=date;*ch;++ch) if (*ch>='a' && *ch<='z') *ch+='A'-'a';
  }
  int inset=round ? w/5 : w/12;
  int date_width=w-2*inset-(!use24?21:0);
  bool solar=shadow_mode && has_location;
  Sun sun={0,0,-1};
  if (solar) {
    sun=solar_position(now);
    dx=dy=0;
    if (sun.up>0) {
      double length=h*.055/sun.up;
      if (length>h*.29) length=h*.29;
      if (sun.north<0 && length*(-sun.north)>y-6) length=(y-6)/(-sun.north);
      if (sun.north>0 && length*sun.north>footer-lower-glyph_h-5)
        length=(footer-lower-glyph_h-5)/sun.north;
      dx=nearest(-sun.east*length);
      dy=nearest(sun.north*length);
    }
  }
  memset(shade,0,sizeof(shade));
  number(ctx,hour_display,w,h,y,glyph_w,glyph_h,dx,dy,true);
  number(ctx,minute,w,h,lower,glyph_w,glyph_h,dx,dy,true);
  graphics_context_set_fill_color(ctx,GColorFromHEX(colors.shade));
  for (int yy=solar ? 0 : y; yy<footer; ++yy) {
    int start=-1;
    for (int x=0; x<=w; ++x) {
      bool fill=x<w && (shade[yy*STRIDE+x/8]&(1u<<(x%8))) && (!mono || (x-yy)%4==0);
      if (fill && start<0) start=x;
      if (!fill && start>=0) {
        graphics_fill_rect(ctx,GRect(start,yy,x-start,1),0,GCornerNone);
        start=-1;
      }
    }
  }
  graphics_context_set_fill_color(ctx,GColorFromHEX(colors.ink));
  number(ctx,hour_display,w,h,y,glyph_w,glyph_h,dx,dy,false);
  number(ctx,minute,w,h,lower,glyph_w,glyph_h,dx,dy,false);
  if (solar && sun.up>0) {
    int measured=date_format ? (int)strlen(date)*5 : 50;
    int center=(!use24 && date_format) ? inset+measured/2 : w/2;
    int radius=measured/2+7, diameter=w<=144 ? 2 : 3;
    int x=center+nearest(radius*sun.east);
    int dot_y=footer-diameter-nearest(radius*sun.up);
    graphics_context_set_fill_color(ctx,GColorFromHEX(colors.paper));
    graphics_fill_circle(ctx,GPoint(x,dot_y),diameter/2+1);
    graphics_context_set_fill_color(ctx,GColorFromHEX(colors.ink));
    graphics_fill_rect(ctx,GRect(x-diameter/2,dot_y-diameter/2,diameter,diameter),
                       diameter==2 ? 0 : 1,GCornersAll);
  }
  if (date_format || !use24 || solar) {
    graphics_context_set_stroke_color(ctx,GColorFromHEX(colors.ink));
    graphics_draw_line(ctx,GPoint(inset,footer),GPoint(w-inset-1,footer));
    graphics_context_set_text_color(ctx,GColorFromHEX(colors.ink));
    if (date_format)
      text(ctx,date,GRect(inset,footer+2,date_width,19),
           use24?GTextAlignmentCenter:GTextAlignmentLeft);
    if (!use24) text(ctx,hour>=12?"PM":"AM",GRect(w-inset-22,footer+2,22,19),GTextAlignmentRight);
  }
}

static void restore(int key, int max, int *setting) {
  if (!persist_exists(key)) return;
  int value=persist_read_int(key);
  if (value>=0 && value<=max) *setting=value;
}

static void update(DictionaryIterator *iter, uint32_t key, int stored, int max, int *setting) {
  Tuple *tuple=dict_find(iter,key);
  if (!tuple) return;
  int value=-1;
  if (tuple->type==TUPLE_INT || tuple->type==TUPLE_UINT) {
    value=tuple->length==1 ? tuple->value->uint8 : tuple->length==2 ? tuple->value->uint16 : tuple->value->int32;
  } else if (tuple->type==TUPLE_CSTRING && strlen(tuple->value->cstring)==1) value=tuple->value->cstring[0]-'0';
  if (value>=0 && value<=max && persist_write_int(stored,value)==(int)sizeof(int32_t)) *setting=value;
}

static void settings(DictionaryIterator *iter,void *context) {
  (void)context;
  update(iter,MESSAGE_KEY_TimeFormat,1,2,&clock_format);
  update(iter,MESSAGE_KEY_DateFormat,2,4,&date_format);
  update(iter,MESSAGE_KEY_Palette,3,3,&theme);
  update(iter,MESSAGE_KEY_ShadowMode,4,1,&shadow_mode);
  Tuple *lat=dict_find(iter,MESSAGE_KEY_SolarLat), *lon=dict_find(iter,MESSAGE_KEY_SolarLon);
  if (lat && lon && lat->type==TUPLE_INT && lon->type==TUPLE_INT &&
      lat->length==4 && lon->length==4) {
    Location incoming={lat->value->int32,lon->value->int32};
    if (incoming.lat>=-900000 && incoming.lat<=900000 &&
        incoming.lon>=-1800000 && incoming.lon<=1800000 &&
        persist_write_data(5,&incoming,sizeof(incoming))==(int)sizeof(incoming)) {
      location=incoming;
      has_location=true;
    }
  }
#if FIXTURE
  Tuple *hour=dict_find(iter,11000),*minute=dict_find(iter,11001);
  if (hour && hour->value->int32>=0 && hour->value->int32<24) hour_override=hour->value->int32;
  if (minute && minute->value->int32>=0 && minute->value->int32<60) minute_override=minute->value->int32;
#endif
  layer_mark_dirty(screen);
}

static void tick(struct tm *time,TimeUnits units) { (void)time; (void)units; layer_mark_dirty(screen); }

int main(void) {
  restore(1,2,&clock_format); restore(2,4,&date_format); restore(3,3,&theme); restore(4,1,&shadow_mode);
  has_location=persist_read_data(5,&location,sizeof(location))==(int)sizeof(location);
  window=window_create();
  Layer *root=window_get_root_layer(window);
  screen=layer_create(layer_get_bounds(root));
  layer_set_update_proc(screen,draw);
  layer_add_child(root,screen);
  window_stack_push(window,true);
  tick_timer_service_subscribe(MINUTE_UNIT,tick);
  app_message_register_inbox_received(settings);
  app_message_open(128,64);
  app_event_loop();
  tick_timer_service_unsubscribe();
  app_message_deregister_callbacks();
  layer_destroy(screen);
  window_destroy(window);
}
