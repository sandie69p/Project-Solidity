#include <stdio.h>
#include "./components/adt.h"

int main(void) {
    Agents agents = init_agents(100000);

    if (agents == NULL) {
        fprintf(stderr, "Errore creazione agenti\n");
        return 1;
    }

    simulate_market(agents, 1000, "market.csv");

    free_agents(agents);

    printf("Simulazione completata. File generato: market.csv\n");

    return 0;
}
