#include <stdio.h>

#include "components/adt.h"
#include "components/dashboard.h"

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

    run_dashboard(agents, coin);

    free_btec(coin);
    free_agents(agents);

    return 0;
}