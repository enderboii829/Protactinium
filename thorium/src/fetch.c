// SPDX-License-Identifier: GPL-3.0-or-later
#include <curl/curl.h>
#include <stdio.h>
#include "fetch.h"

int th_fetch(const char *url, const char *dest) {
    char part[4096];
    snprintf(part, sizeof(part), "%s.part", dest);

    FILE *f = fopen(part, "wb");
    if(!f) {
        perror(part);
        return 1;
    }

    CURL *c = curl_easy_init();
    if(!c) {
        fclose(f);
        remove(part);
        return 1;
    }

    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "thorium/01");
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");

    CURLcode rc = curl_easy_perform(c);

    if(fclose(f) != 0)
        rc = CURLE_WRITE_ERROR;

    if (rc != CURLE_OK) {
        fprintf(stderr, "fetch failed: %s\n", curl_easy_strerror(rc));
        remove(part);
        return 1;
    }


    if(rename(part, dest) != 0) {
        perror(dest);
        remove(part);
        return 1;
    }
    return 0;

}