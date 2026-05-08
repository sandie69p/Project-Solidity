#ifndef ADT_H
#define ADT_H

#include <stddef.h>

typedef struct Agents *Agents;
typedef struct BTEc *BTEc;

Agents init_agents(size_t count);
BTEc init_btec(void);

void free_agents(Agents agents);
void free_btec(BTEc coin);

void simulate_hidden_events(Agents agents, BTEc coin, size_t events);

double btec_get_price(BTEc coin);
double btec_get_treasury(BTEc coin);
double btec_get_burned_supply(BTEc coin);
double btec_get_circulating_supply(BTEc coin);
double btec_get_total_supply(BTEc coin);
double btec_get_last_buy_volume(BTEc coin);
double btec_get_last_sell_volume(BTEc coin);
double btec_get_last_sentiment(BTEc coin);

const char *btec_get_name(BTEc coin);
const char *btec_get_symbol(BTEc coin);

size_t agents_get_count(Agents agents);
size_t agents_get_holders(Agents agents);

#endif