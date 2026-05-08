#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include "dashboard.h"

#define WINDOW_WIDTH 1200
#define WINDOW_HEIGHT 760

#define MAX_CANDLES 180
#define EVENTS_PER_FRAME 3000
#define EVENTS_PER_SIM_SECOND 100

typedef enum Timeframe {
    TF_5M,
    TF_10M,
    TF_15M,
    TF_1H,
    TF_4H
} Timeframe;

typedef struct Candle {
    double open;
    double high;
    double low;
    double close;

    double buy_volume;
    double sell_volume;

    unsigned long events;
} Candle;

typedef struct CandleBuilder {
    double open;
    double high;
    double low;
    double close;

    double buy_volume;
    double sell_volume;

    unsigned long elapsed_events;
    int initialized;
} CandleBuilder;

typedef struct Dashboard {
    SDL_Window *window;
    SDL_Renderer *renderer;

    TTF_Font *font_small;
    TTF_Font *font_medium;
    TTF_Font *font_large;

    Candle candles[MAX_CANDLES];
    size_t candle_count;

    CandleBuilder builder;

    Timeframe timeframe;
    unsigned long total_events;
} Dashboard;

static const char *timeframe_name(Timeframe tf) {
    switch (tf) {
        case TF_5M: return "5m";
        case TF_10M: return "10m";
        case TF_15M: return "15m";
        case TF_1H: return "1h";
        case TF_4H: return "4h";
        default: return "?";
    }
}

static unsigned long timeframe_to_events(Timeframe tf) {
    switch (tf) {
        case TF_5M: return 5UL * 60UL * EVENTS_PER_SIM_SECOND;
        case TF_10M: return 10UL * 60UL * EVENTS_PER_SIM_SECOND;
        case TF_15M: return 15UL * 60UL * EVENTS_PER_SIM_SECOND;
        case TF_1H: return 60UL * 60UL * EVENTS_PER_SIM_SECOND;
        case TF_4H: return 4UL * 60UL * 60UL * EVENTS_PER_SIM_SECOND;
        default: return 5UL * 60UL * EVENTS_PER_SIM_SECOND;
    }
}

static void reset_candles(Dashboard *dash, double price) {
    dash->candle_count = 0;
    memset(dash->candles, 0, sizeof(dash->candles));

    dash->builder.open = price;
    dash->builder.high = price;
    dash->builder.low = price;
    dash->builder.close = price;
    dash->builder.buy_volume = 0.0;
    dash->builder.sell_volume = 0.0;
    dash->builder.elapsed_events = 0;
    dash->builder.initialized = 1;
}

static void push_candle(Dashboard *dash, Candle candle) {
    if (dash->candle_count < MAX_CANDLES) {
        dash->candles[dash->candle_count++] = candle;
        return;
    }

    for (size_t i = 1; i < MAX_CANDLES; i++) {
        dash->candles[i - 1] = dash->candles[i];
    }

    dash->candles[MAX_CANDLES - 1] = candle;
}

static void update_candle_builder(Dashboard *dash, BTEc coin, unsigned long events) {
    double price = btec_get_price(coin);

    if (!dash->builder.initialized) {
        reset_candles(dash, price);
    }

    if (price > dash->builder.high) dash->builder.high = price;
    if (price < dash->builder.low) dash->builder.low = price;

    dash->builder.close = price;
    dash->builder.buy_volume += btec_get_last_buy_volume(coin);
    dash->builder.sell_volume += btec_get_last_sell_volume(coin);
    dash->builder.elapsed_events += events;

    unsigned long needed = timeframe_to_events(dash->timeframe);

    if (dash->builder.elapsed_events >= needed) {
        Candle c;

        c.open = dash->builder.open;
        c.high = dash->builder.high;
        c.low = dash->builder.low;
        c.close = dash->builder.close;
        c.buy_volume = dash->builder.buy_volume;
        c.sell_volume = dash->builder.sell_volume;
        c.events = dash->builder.elapsed_events;

        push_candle(dash, c);

        dash->builder.open = price;
        dash->builder.high = price;
        dash->builder.low = price;
        dash->builder.close = price;
        dash->builder.buy_volume = 0.0;
        dash->builder.sell_volume = 0.0;
        dash->builder.elapsed_events = 0;
        dash->builder.initialized = 1;
    }
}

static void set_color(SDL_Renderer *r, int red, int green, int blue, int alpha) {
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
}

static void draw_text(SDL_Renderer *renderer, TTF_Font *font, const char *text, int x, int y, SDL_Color color) {
    SDL_Surface *surface = TTF_RenderUTF8_Blended(font, text, color);

    if (surface == NULL) {
        return;
    }

    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);

    if (texture == NULL) {
        SDL_FreeSurface(surface);
        return;
    }

    SDL_Rect dst;
    dst.x = x;
    dst.y = y;
    dst.w = surface->w;
    dst.h = surface->h;

    SDL_RenderCopy(renderer, texture, NULL, &dst);

    SDL_DestroyTexture(texture);
    SDL_FreeSurface(surface);
}

static void draw_rect(SDL_Renderer *renderer, int x, int y, int w, int h, int r, int g, int b) {
    SDL_Rect rect = { x, y, w, h };
    set_color(renderer, r, g, b, 255);
    SDL_RenderFillRect(renderer, &rect);
}

static void draw_card(
    SDL_Renderer *renderer,
    TTF_Font *label_font,
    TTF_Font *value_font,
    const char *label,
    const char *value,
    int x,
    int y,
    int w,
    int h
) {
    SDL_Color muted = { 160, 170, 180, 255 };
    SDL_Color white = { 240, 245, 250, 255 };

    draw_rect(renderer, x, y, w, h, 30, 34, 44);

    SDL_Rect border = { x, y, w, h };
    set_color(renderer, 55, 62, 78, 255);
    SDL_RenderDrawRect(renderer, &border);

    draw_text(renderer, label_font, label, x + 16, y + 12, muted);
    draw_text(renderer, value_font, value, x + 16, y + 42, white);
}

static int load_fonts(Dashboard *dash) {
    const char *paths[] = {
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf"
    };

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        dash->font_small = TTF_OpenFont(paths[i], 15);
        dash->font_medium = TTF_OpenFont(paths[i], 22);
        dash->font_large = TTF_OpenFont(paths[i], 34);

        if (dash->font_small && dash->font_medium && dash->font_large) {
            return 1;
        }

        if (dash->font_small) TTF_CloseFont(dash->font_small);
        if (dash->font_medium) TTF_CloseFont(dash->font_medium);
        if (dash->font_large) TTF_CloseFont(dash->font_large);

        dash->font_small = NULL;
        dash->font_medium = NULL;
        dash->font_large = NULL;
    }

    return 0;
}

static int price_to_y(double price, double min_price, double max_price, int y, int h) {
    double normalized = (price - min_price) / (max_price - min_price);
    return y + h - (int)(normalized * h);
}

static void draw_timeframe_buttons(Dashboard *dash, int x, int y) {
    SDL_Color white = { 240, 245, 250, 255 };
    SDL_Color muted = { 160, 170, 180, 255 };

    Timeframe frames[] = { TF_5M, TF_10M, TF_15M, TF_1H, TF_4H };

    for (int i = 0; i < 5; i++) {
        int bx = x + i * 78;
        int active = dash->timeframe == frames[i];

        if (active) {
            draw_rect(dash->renderer, bx, y, 64, 32, 55, 85, 105);
        } else {
            draw_rect(dash->renderer, bx, y, 64, 32, 28, 32, 42);
        }

        SDL_Rect border = { bx, y, 64, 32 };
        set_color(dash->renderer, 70, 80, 95, 255);
        SDL_RenderDrawRect(dash->renderer, &border);

        char label[16];
        snprintf(label, sizeof(label), "%d %s", i + 1, timeframe_name(frames[i]));

        draw_text(
            dash->renderer,
            dash->font_small,
            label,
            bx + 10,
            y + 7,
            active ? white : muted
        );
    }
}

static void draw_candlestick_chart(Dashboard *dash, int x, int y, int w, int h) {
    SDL_Renderer *renderer = dash->renderer;

    draw_rect(renderer, x, y, w, h, 18, 22, 32);

    SDL_Rect border = { x, y, w, h };
    set_color(renderer, 55, 62, 78, 255);
    SDL_RenderDrawRect(renderer, &border);

    Candle live = {
        dash->builder.open,
        dash->builder.high,
        dash->builder.low,
        dash->builder.close,
        dash->builder.buy_volume,
        dash->builder.sell_volume,
        dash->builder.elapsed_events
    };

    size_t total = dash->candle_count + 1;

    if (total < 2) {
        SDL_Color muted = { 160, 170, 180, 255 };
        draw_text(renderer, dash->font_medium, "Building candles...", x + 30, y + 30, muted);
        return;
    }

    double min_price = live.low;
    double max_price = live.high;

    for (size_t i = 0; i < dash->candle_count; i++) {
        if (dash->candles[i].low < min_price) min_price = dash->candles[i].low;
        if (dash->candles[i].high > max_price) max_price = dash->candles[i].high;
    }

    if (max_price - min_price < 0.000001) {
        max_price += 0.01;
        min_price -= 0.01;
    }

    set_color(renderer, 45, 55, 70, 255);

    for (int i = 1; i < 6; i++) {
        int gy = y + (h * i) / 6;
        SDL_RenderDrawLine(renderer, x, gy, x + w, gy);
    }

    int visible = MAX_CANDLES;
    int candle_gap = 3;
    int candle_width = w / visible - candle_gap;

    if (candle_width < 3) candle_width = 3;
    if (candle_width > 10) candle_width = 10;

    int start_x = x + 12;

    for (size_t i = 0; i < total; i++) {
        Candle c;

        if (i < dash->candle_count) {
            c = dash->candles[i];
        } else {
            c = live;
        }

        int cx = start_x + (int)i * (candle_width + candle_gap);

        if (cx + candle_width >= x + w) {
            break;
        }

        int y_open = price_to_y(c.open, min_price, max_price, y + 12, h - 24);
        int y_close = price_to_y(c.close, min_price, max_price, y + 12, h - 24);
        int y_high = price_to_y(c.high, min_price, max_price, y + 12, h - 24);
        int y_low = price_to_y(c.low, min_price, max_price, y + 12, h - 24);

        int center_x = cx + candle_width / 2;
        int bullish = c.close >= c.open;

        if (bullish) {
            set_color(renderer, 60, 220, 150, 255);
        } else {
            set_color(renderer, 235, 80, 95, 255);
        }

        SDL_RenderDrawLine(renderer, center_x, y_high, center_x, y_low);

        int body_y = y_open < y_close ? y_open : y_close;
        int body_h = abs(y_close - y_open);

        if (body_h < 2) {
            body_h = 2;
        }

        SDL_Rect body = {
            cx,
            body_y,
            candle_width,
            body_h
        };

        SDL_RenderFillRect(renderer, &body);
    }

    SDL_Color muted = { 160, 170, 180, 255 };

    char max_buf[64];
    char min_buf[64];
    char tf_buf[64];

    snprintf(max_buf, sizeof(max_buf), "%.6f", max_price);
    snprintf(min_buf, sizeof(min_buf), "%.6f", min_price);
    snprintf(tf_buf, sizeof(tf_buf), "Timeframe: %s", timeframe_name(dash->timeframe));

    draw_text(renderer, dash->font_small, max_buf, x + 10, y + 8, muted);
    draw_text(renderer, dash->font_small, min_buf, x + 10, y + h - 28, muted);
    draw_text(renderer, dash->font_small, tf_buf, x + w - 130, y + 8, muted);
}

static void render_dashboard(Dashboard *dash, Agents agents, BTEc coin) {
    SDL_Renderer *renderer = dash->renderer;

    set_color(renderer, 12, 16, 24, 255);
    SDL_RenderClear(renderer);

    SDL_Color white = { 240, 245, 250, 255 };
    SDL_Color muted = { 160, 170, 180, 255 };

    char title[128];
    snprintf(title, sizeof(title), "%s / USD", btec_get_symbol(coin));

    draw_text(renderer, dash->font_large, title, 40, 24, white);
    draw_text(renderer, dash->font_small, "Hidden event-driven agent market | Candlestick dashboard", 42, 68, muted);

    draw_timeframe_buttons(dash, 780, 34);

    double price = btec_get_price(coin);
    double circulating = btec_get_circulating_supply(coin);
    double market_cap = price * circulating;
    size_t holders = agents_get_holders(agents);
    size_t total_agents = agents_get_count(agents);

    char price_buf[64];
    char cap_buf[64];
    char holders_buf[64];
    char treasury_buf[64];
    char circ_buf[64];
    char burned_buf[64];
    char buy_buf[64];
    char sell_buf[64];

    snprintf(price_buf, sizeof(price_buf), "$ %.6f", price);
    snprintf(cap_buf, sizeof(cap_buf), "$ %.2f", market_cap);
    snprintf(holders_buf, sizeof(holders_buf), "%zu / %zu", holders, total_agents);
    snprintf(treasury_buf, sizeof(treasury_buf), "$ %.2f", btec_get_treasury(coin));
    snprintf(circ_buf, sizeof(circ_buf), "%.2f BTEC", circulating);
    snprintf(burned_buf, sizeof(burned_buf), "%.2f BTEC", btec_get_burned_supply(coin));
    snprintf(buy_buf, sizeof(buy_buf), "$ %.2f", btec_get_last_buy_volume(coin));
    snprintf(sell_buf, sizeof(sell_buf), "$ %.2f", btec_get_last_sell_volume(coin));

    draw_card(renderer, dash->font_small, dash->font_medium, "Price", price_buf, 40, 105, 260, 88);
    draw_card(renderer, dash->font_small, dash->font_medium, "Market Cap", cap_buf, 320, 105, 260, 88);
    draw_card(renderer, dash->font_small, dash->font_medium, "Holders", holders_buf, 600, 105, 260, 88);
    draw_card(renderer, dash->font_small, dash->font_medium, "Treasury", treasury_buf, 880, 105, 260, 88);

    draw_card(renderer, dash->font_small, dash->font_medium, "Circulating Supply", circ_buf, 40, 210, 260, 88);
    draw_card(renderer, dash->font_small, dash->font_medium, "Burned Supply", burned_buf, 320, 210, 260, 88);
    draw_card(renderer, dash->font_small, dash->font_medium, "Buy Volume", buy_buf, 600, 210, 260, 88);
    draw_card(renderer, dash->font_small, dash->font_medium, "Sell Volume", sell_buf, 880, 210, 260, 88);

    draw_text(renderer, dash->font_medium, "Candlestick Chart", 40, 330, white);
    draw_candlestick_chart(dash, 40, 370, 1100, 330);

    SDL_RenderPresent(renderer);
}

int run_dashboard(Agents agents, BTEc coin) {
    Dashboard dash;
    memset(&dash, 0, sizeof(Dashboard));

    dash.timeframe = TF_5M;
    dash.total_events = 0;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init error: %s\n", SDL_GetError());
        return 0;
    }

    if (TTF_Init() != 0) {
        fprintf(stderr, "TTF_Init error: %s\n", TTF_GetError());
        SDL_Quit();
        return 0;
    }

    dash.window = SDL_CreateWindow(
        "BTEc Market Simulator",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        SDL_WINDOW_SHOWN
    );

    if (dash.window == NULL) {
        fprintf(stderr, "SDL_CreateWindow error: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 0;
    }

    dash.renderer = SDL_CreateRenderer(
        dash.window,
        -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );

    if (dash.renderer == NULL) {
        fprintf(stderr, "SDL_CreateRenderer error: %s\n", SDL_GetError());
        SDL_DestroyWindow(dash.window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }

    if (!load_fonts(&dash)) {
        fprintf(stderr, "Errore: font non trovato.\n");
        SDL_DestroyRenderer(dash.renderer);
        SDL_DestroyWindow(dash.window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }

    reset_candles(&dash, btec_get_price(coin));

    int running = 1;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            }

            if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.sym == SDLK_ESCAPE) {
                    running = 0;
                }

                if (event.key.keysym.sym == SDLK_1) {
                    dash.timeframe = TF_5M;
                    reset_candles(&dash, btec_get_price(coin));
                }

                if (event.key.keysym.sym == SDLK_2) {
                    dash.timeframe = TF_10M;
                    reset_candles(&dash, btec_get_price(coin));
                }

                if (event.key.keysym.sym == SDLK_3) {
                    dash.timeframe = TF_15M;
                    reset_candles(&dash, btec_get_price(coin));
                }

                if (event.key.keysym.sym == SDLK_4) {
                    dash.timeframe = TF_1H;
                    reset_candles(&dash, btec_get_price(coin));
                }

                if (event.key.keysym.sym == SDLK_5) {
                    dash.timeframe = TF_4H;
                    reset_candles(&dash, btec_get_price(coin));
                }
            }
        }

        simulate_hidden_events(agents, coin, EVENTS_PER_FRAME);
        dash.total_events += EVENTS_PER_FRAME;

        update_candle_builder(&dash, coin, EVENTS_PER_FRAME);
        render_dashboard(&dash, agents, coin);

        SDL_Delay(16);
    }

    TTF_CloseFont(dash.font_small);
    TTF_CloseFont(dash.font_medium);
    TTF_CloseFont(dash.font_large);

    SDL_DestroyRenderer(dash.renderer);
    SDL_DestroyWindow(dash.window);

    TTF_Quit();
    SDL_Quit();

    return 1;
}