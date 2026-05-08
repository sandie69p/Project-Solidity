#include <stdio.h>
#include "adt.h"

int main(void) {
    Agents agents = init_agents(100000);

    if (agents == NULL) {
        fprintf(stderr, "Errore creazione agenti\n");
        return 1;
    }

    BTEc coin = init_btec();

    if (coin == NULL) {
        fprintf(stderr, "Errore creazione BTEc\n");
        free_agents(agents);
        return 1;
    }

    simulate_market(agents, coin, 1000, "market.csv");

    free_btec(coin);
    free_agents(agents);

    printf("Simulazione completata. File generato: market.csv\n");

    return 0;
}