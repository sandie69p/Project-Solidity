#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <time.h>

#include "adt.h"

#define MIN_CAPITAL 10.0
#define MAX_CAPITAL 1000000.0
#define PARETO_ALPHA 1.7

#define INITIAL_PRICE 1.0
#define MARKET_LIQUIDITY 500000.0
#define PRICE_SENSITIVITY 0.08

#define BUY_BASE_PROB 0.04
#define SELL_BASE_PROB 0.02

#define MAX_BUY_FRACTION 0.15
#define MAX_SELL_FRACTION 0.25

#define BUY_FEE 0.003
#define SELL_FEE 0.003

struct Wallet {
    unsigned char address[20];
    unsigned char private_key[32];
};

struct User {
    uint64_t id;
    struct Wallet wallet;

    double coin;
    double stable;
    double avg_buy_price;

    double risk;
    double greed;
    double fear;
    double interest;
};

struct Agents {
    size_t count;
    struct User *users;
};

static double random01(void) {
    return (double)rand() / (double)RAND_MAX;
}

static double random_range(double min, double max) {
    return min + random01() * (max - min);
}

static double clamp(double x, double min, double max) {
    if (x < min) return min;
    if (x > max) return max;
    return x;
}

static double sigmoid(double x) {
    return 1.0 / (1.0 + exp(-x));
}

static double generate_capital(void) {
    double u = random01();

    if (u >= 1.0) {
        u = 0.999999;
    }

    double capital = MIN_CAPITAL * pow(1.0 / (1.0 - u), 1.0 / PARETO_ALPHA);

    if (capital > MAX_CAPITAL) {
        capital = MAX_CAPITAL;
    }

    return capital;
}

Agents init_agents(size_t count) {
    srand((unsigned int)time(NULL));

    Agents agents = malloc(sizeof(struct Agents));

    if (agents == NULL) {
        return NULL;
    }

    agents->count = count;
    agents->users = calloc(count, sizeof(struct User));

    if (agents->users == NULL) {
        free(agents);
        return NULL;
    }

    for (size_t i = 0; i < count; i++) {
        double capital = generate_capital();

        agents->users[i].id = i;

        agents->users[i].coin = 0.0;
        agents->users[i].stable = capital;
        agents->users[i].avg_buy_price = 0.0;

        agents->users[i].risk = random01();
        agents->users[i].greed = random01();
        agents->users[i].fear = random01();

        /*
            Interesse verso il mercato.
            Valori bassi = agente quasi inattivo.
            Valori alti = agente più propenso a comprare.
        */
        agents->users[i].interest = pow(random01(), 1.8);
    }

    return agents;
}

void free_agents(Agents agents) {
    if (agents == NULL) {
        return;
    }

    free(agents->users);
    free(agents);
}

static double get_profit_ratio(struct User *u, double price) {
    if (u->coin <= 0.0 || u->avg_buy_price <= 0.0) {
        return 0.0;
    }

    return (price - u->avg_buy_price) / u->avg_buy_price;
}

static double get_market_sentiment(void) {
    double event = random01();

    if (event < 0.01) {
        return random_range(0.50, 1.20);      // news molto positiva
    }

    if (event < 0.03) {
        return random_range(0.15, 0.50);      // news positiva
    }

    if (event < 0.05) {
        return random_range(-0.50, -0.15);    // news negativa
    }

    if (event < 0.06) {
        return random_range(-1.20, -0.50);    // paura forte
    }

    return random_range(-0.05, 0.05);         // rumore normale
}

static double buy_coin(struct User *u, double price, double amount_stable) {
    if (amount_stable <= 0.0 || amount_stable > u->stable) {
        return 0.0;
    }

    double fee = amount_stable * BUY_FEE;
    double net_stable = amount_stable - fee;

    double bought_coin = net_stable / price;

    double old_value = u->coin * u->avg_buy_price;
    double new_value = net_stable;

    u->coin += bought_coin;
    u->stable -= amount_stable;

    if (u->coin > 0.0) {
        u->avg_buy_price = (old_value + new_value) / u->coin;
    }

    return fee;
}

static double sell_coin(struct User *u, double price, double amount_coin) {
    if (amount_coin <= 0.0 || amount_coin > u->coin) {
        return 0.0;
    }

    double gross_stable = amount_coin * price;
    double fee = gross_stable * SELL_FEE;
    double net_stable = gross_stable - fee;

    u->coin -= amount_coin;
    u->stable += net_stable;

    if (u->coin <= 0.0000001) {
        u->coin = 0.0;
        u->avg_buy_price = 0.0;
    }

    return fee;
}

void simulate_market(Agents agents, size_t ticks, const char *csv_path) {
    if (agents == NULL || agents->users == NULL) {
        return;
    }

    FILE *csv = fopen(csv_path, "w");

    if (csv == NULL) {
        fprintf(stderr, "Errore apertura file CSV\n");
        return;
    }

    fprintf(
        csv,
        "tick,price,buy_volume,sell_volume,fees,holders,total_coin,total_stable,market_sentiment\n"
    );

    double price = INITIAL_PRICE;
    double treasury_fees = 0.0;

    for (size_t t = 0; t < ticks; t++) {
        double buy_volume = 0.0;
        double sell_volume = 0.0;
        double tick_fees = 0.0;

        size_t holders = 0;
        double total_coin = 0.0;
        double total_stable = 0.0;

        double market_sentiment = get_market_sentiment();

        for (size_t i = 0; i < agents->count; i++) {
            struct User *u = &agents->users[i];

            double profit = get_profit_ratio(u, price);

            double sell_prob = SELL_BASE_PROB;

            if (u->coin > 0.0) {
                double greed_effect = sigmoid(8.0 * (profit - 0.20)) * u->greed;
                double fear_effect = sigmoid(10.0 * (-profit - 0.25)) * u->fear;
                double bad_news_effect = sigmoid(-4.0 * market_sentiment) * u->fear;

                sell_prob += 0.45 * greed_effect;
                sell_prob += 0.35 * fear_effect;
                sell_prob += 0.20 * bad_news_effect;
            }

            sell_prob = clamp(sell_prob, 0.0, 0.95);

            double buy_prob = BUY_BASE_PROB;

            if (u->stable > 0.0) {
                double fomo_effect = sigmoid(4.0 * profit) * u->risk;
                double good_news_effect = sigmoid(4.0 * market_sentiment) * u->interest;

                buy_prob += 0.20 * fomo_effect;
                buy_prob += 0.25 * good_news_effect;
                buy_prob *= u->interest;
            }

            buy_prob = clamp(buy_prob, 0.0, 0.80);

            if (u->coin > 0.0 && random01() < sell_prob) {
                double sell_fraction = random01() * MAX_SELL_FRACTION;
                double amount_coin = u->coin * sell_fraction;
                double gross_value = amount_coin * price;

                tick_fees += sell_coin(u, price, amount_coin);
                sell_volume += gross_value;
            }

            if (u->stable > 0.0 && random01() < buy_prob) {
                double buy_fraction = random01() * MAX_BUY_FRACTION;
                double amount_stable = u->stable * buy_fraction;

                tick_fees += buy_coin(u, price, amount_stable);
                buy_volume += amount_stable;
            }

            if (u->coin > 0.0) {
                holders++;
            }

            total_coin += u->coin;
            total_stable += u->stable;
        }

        treasury_fees += tick_fees;

        double imbalance = (buy_volume - sell_volume) / MARKET_LIQUIDITY;

        /*
            Il sentiment non cambia il prezzo direttamente in modo enorme.
            Lo influenza leggermente, oltre a influenzare buy/sell probability.
        */
        double sentiment_price_effect = 0.005 * market_sentiment;

        price = price * (1.0 + PRICE_SENSITIVITY * imbalance + sentiment_price_effect);

        if (price < 0.0001) {
            price = 0.0001;
        }

        fprintf(
            csv,
            "%zu,%.8f,%.8f,%.8f,%.8f,%zu,%.8f,%.8f,%.8f\n",
            t,
            price,
            buy_volume,
            sell_volume,
            tick_fees,
            holders,
            total_coin,
            total_stable,
            market_sentiment
        );

        if (t % 100 == 0) {
            printf(
                "Tick %zu | Price: %.6f | Buy: %.2f | Sell: %.2f | Fees: %.2f | Holders: %zu | Sentiment: %.3f\n",
                t,
                price,
                buy_volume,
                sell_volume,
                treasury_fees,
                holders,
                market_sentiment
            );
        }
    }

    fclose(csv);
}
