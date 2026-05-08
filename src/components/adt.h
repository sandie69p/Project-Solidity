#ifndef ADT_H
#define ADT_H

#include <stddef.h>

typedef struct Agents *Agents;

Agents init_agents(size_t count);
void free_agents(Agents agents);

void simulate_market(Agents agents, size_t ticks, const char *csv_path);

#endif
