#ifndef ADT_H
#define ADT_H

#include <stddef.h>

typedef struct Agents *Agents;
typedef struct BTEc *BTEc;

Agents init_agents(size_t count);
BTEc init_btec(void);

void free_agents(Agents agents);
void free_btec(BTEc coin);

void simulate_market(Agents agents, BTEc coin, size_t ticks, const char *csv_path);

#endif