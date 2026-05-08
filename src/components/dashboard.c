#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include "dashboard.h"

#define WINDOW_WIDTH 1100
#define WINDOW_HEIGHT 720

#define HISTORY_SIZE 240
#define EVENTS_PER_FRAME 2500

typedef struct Dashboard {
    SDL_Window *window;
    SDL_Renderer *renderer;
    TTF_Font *font_small;
    TTF_Font *font_medium;
    TTF_Font *font_large;

    double price_history[HISTORY_SIZE];
    size_t history_count;
} Dashboard;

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
        dash->font_large = TTF_OpenFont(paths[i], 36);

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

static void push_price(Dashboard *dash, double price) {
    if (dash->history_count < HISTORY_SIZE) {
        dash->price_history[dash->history_count++] = price;
        return;
    }

    for (size_t i = 1; i < HISTORY_SIZE; i++) {
        dash->price_history[i - 1] = dash->price_history[i];
    }

    dash->price_history[HISTORY_SIZE - 1] = price;
}

static void draw_price_chart(Dashboard *dash, int x, int y, int w, int h) {
    SDL_Renderer *renderer = dash->renderer;

    draw_rect(renderer, x, y, w, h, 20, 24, 34);

    SDL_Rect border = { x, y, w, h };
    set_color(renderer, 55, 62, 78, 255);
    SDL_RenderDrawRect(renderer, &border);

    if (dash->history_count < 2) {
        return;
    }

    double min_price = dash->price_history[0];
    double max_price = dash->price_history[0];

    for (size_t i = 1; i < dash->history_count; i++) {
        if (dash->price_history[i] < min_price) min_price = dash->price_history[i];
        if (dash->price_history[i] > max_price) max_price = dash->price_history[i];
    }

    if (max_price - min_price < 0.000001) {
        max_price += 0.01;
        min_price -= 0.01;
    }

    set_color(renderer, 65, 75, 95, 255);

    for (int i = 1; i < 5; i++) {
        int gy = y + (h * i) / 5;
        SDL_RenderDrawLine(renderer, x, gy, x + w, gy);
    }

    set_color(renderer, 80, 210, 160, 255);

    for (size_t i = 1; i < dash->history_count; i++) {
        int x1 = x + (int)(((double)(i - 1) / (HISTORY_SIZE - 1)) * w);
        int x2 = x + (int)(((double)i / (HISTORY_SIZE - 1)) * w);

        double p1 = dash->price_history[i - 1];
        double p2 = dash->price_history[i];

        int y1 = y + h - (int)(((p1 - min_price) / (max_price - min_price)) * h);
        int y2 = y + h - (int)(((p2 - min_price) / (max_price - min_price)) * h);

        SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
    }

    SDL_Color muted = { 160, 170, 180, 255 };
    char max_buf[64];
    char min_buf[64];

    snprintf(max_buf, sizeof(max_buf), "%.4f", max_price);
    snprintf(min_buf, sizeof(min_buf), "%.4f", min_price);

    draw_text(renderer, dash->font_small, max_buf, x + 10, y + 8, muted);
    draw_text(renderer, dash->font_small, min_buf, x + 10, y + h - 28, muted);
}

static void render_dashboard(Dashboard *dash, Agents agents, BTEc coin) {
    SDL_Renderer *renderer = dash->renderer;

    set_color(renderer, 12, 16, 24, 255);
    SDL_RenderClear(renderer);

    SDL_Color white = { 240, 245, 250, 255 };
    SDL_Color muted = { 160, 170, 180, 255 };

    char title[128];
    snprintf(title, sizeof(title), "%s Live Market", btec_get_name(coin));

    draw_text(renderer, dash->font_large, title, 40, 28, white);
    draw_text(renderer, dash->font_small, "Hidden agent-based simulation running in background", 42, 76, muted);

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
    char sentiment_buf[64];

    snprintf(price_buf, sizeof(price_buf), "$ %.6f", price);
    snprintf(cap_buf, sizeof(cap_buf), "$ %.2f", market_cap);
    snprintf(holders_buf, sizeof(holders_buf), "%zu / %zu", holders, total_agents);
    snprintf(treasury_buf, sizeof(treasury_buf), "$ %.2f", btec_get_treasury(coin));
    snprintf(circ_buf, sizeof(circ_buf), "%.2f BTEC", circulating);
    snprintf(burned_buf, sizeof(burned_buf), "%.2f BTEC", btec_get_burned_supply(coin));
    snprintf(buy_buf, sizeof(buy_buf), "$ %.2f", btec_get_last_buy_volume(coin));
    snprintf(sell_buf, sizeof(sell_buf), "$ %.2f", btec_get_last_sell_volume(coin));
    snprintf(sentiment_buf, sizeof(sentiment_buf), "%.3f", btec_get_last_sentiment(coin));

    draw_card(renderer, dash->font_small, dash->font_medium, "Price", price_buf, 40, 120, 240, 92);
    draw_card(renderer, dash->font_small, dash->font_medium, "Market Cap", cap_buf, 300, 120, 240, 92);
    draw_card(renderer, dash->font_small, dash->font_medium, "Holders", holders_buf, 560, 120, 240, 92);
    draw_card(renderer, dash->font_small, dash->font_medium, "Treasury", treasury_buf, 820, 120, 240, 92);

    draw_card(renderer, dash->font_small, dash->font_medium, "Circulating Supply", circ_buf, 40, 230, 240, 92);
    draw_card(renderer, dash->font_small, dash->font_medium, "Burned Supply", burned_buf, 300, 230, 240, 92);
    draw_card(renderer, dash->font_small, dash->font_medium, "Buy Volume", buy_buf, 560, 230, 240, 92);
    draw_card(renderer, dash->font_small, dash->font_medium, "Sell Volume", sell_buf, 820, 230, 240, 92);

    draw_card(renderer, dash->font_small, dash->font_medium, "Sentiment", sentiment_buf, 40, 340, 240, 92);

    draw_text(renderer, dash->font_medium, "Price Chart", 40, 462, white);
    draw_price_chart(dash, 40, 500, 1020, 170);

    SDL_RenderPresent(renderer);
}

int run_dashboard(Agents agents, BTEc coin) {
    Dashboard dash;
    memset(&dash, 0, sizeof(Dashboard));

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

    int running = 1;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            }

            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                running = 0;
            }
        }

        simulate_hidden_events(agents, coin, EVENTS_PER_FRAME);
        push_price(&dash, btec_get_price(coin));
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