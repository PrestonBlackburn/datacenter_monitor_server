#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include "libpq-fe.h"
#include <curl/curl.h>

#define CHECK_INTERVAL_SEC (60 * 60)
#define PING_RETRIES 3

struct config {
    const char *host;
    const char *port;
    const char *dbname;
    const char *user;
    const char *pass;
    const char *ping_url;
};

static const char *require_env(const char *name) {
    const char *env = getenv(name);
    if (env == NULL || *env == '\0') {
        fprintf(stderr, "missing required env var: %s\n", name);
        exit(1);
    }
    return env;
}

static void load_config(struct config *cfg) {
    cfg -> host = require_env("POSTGRES_HOST");
    cfg -> port = require_env("POSTGRES_PORT");
    cfg -> dbname = require_env("POSTGRES_DB");
    cfg -> user =  require_env("SENSOR_SVC_USER");
    cfg -> pass = require_env("SENSOR_SVC_PASSWORD");
    cfg -> ping_url = require_env("DATABASE_HEALTHCHECK");
}


static bool connect_successful(const struct config *cfg) {

    const char *keys[] = {"host", "port", "dbname", "user", "password", "connect_timeout", NULL};
    const char *vals[] = {cfg->host, cfg->port, cfg->dbname, cfg->user, cfg->pass, "5", NULL};
    bool db_online = false;

    PGconn *conn = PQconnectdbParams(keys, vals, 0);

    if (PQstatus(conn) != CONNECTION_OK)
    {
        fprintf(stderr, "connection failed: %s", PQerrorMessage(conn));
        PQfinish(conn);
        return false;
    }

    PGresult *res = PQexec(conn, "SELECT 1");
    if (PQresultStatus(res) != PGRES_TUPLES_OK)
    {
        fprintf(stderr, "SELECT failed: %s", PQerrorMessage(conn));
    } else {
        printf("Database online\n");
        db_online = true;
    }
    
    PQclear(res);
    PQfinish(conn);
    return db_online;
}

static bool send_ping(CURL *curl, const char *base_url, const char *suffix) {

    char url[512];
    int n = snprintf(url, sizeof url, "%s%s", base_url, suffix);
    if (n<0 || (size_t)n >= sizeof url) {
        fprintf(stderr, "ping URL too long\n");
        return false;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);   /* HTTP 4xx/5xx = error */
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NULL); /* discard response body */

    for (int attempt = 1; attempt <= PING_RETRIES; attempt++) {
        CURLcode rc = curl_easy_perform(curl);
        if (rc == CURLE_OK) {
            return true;
        }
        fprintf(stderr, "ping attempt %d/%d failed: %s\n",
            attempt, PING_RETRIES, curl_easy_strerror(rc)
        );
        if (attempt < PING_RETRIES) {
            sleep(2);
        }
    }
    return false;

}


int main(int argc, char **argv) {
    bool once = (argc > 1 && strcmp(argv[1], "--once") == 0);
    struct config cfg;
    load_config(&cfg);

    curl_global_init(CURL_GLOBAL_DEFAULT);
    CURL *curl = curl_easy_init();

    if (curl == NULL) {
        fprintf(stderr, "curl_easy_init failed\n");
        return 1;
    }
    
    int exit_code = 0;

    do {
        bool healthy = connect_successful(&cfg);
        if (!send_ping(curl, cfg.ping_url, healthy ? "" : "/fail")) {
            exit_code = 1;
        }
        if (!healthy) {
            exit_code = 1;
        }
        if (!once) {
            sleep(CHECK_INTERVAL_SEC);
        }
    } while (!once);

    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return exit_code;
}