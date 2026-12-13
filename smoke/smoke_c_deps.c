#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <curl/curl.h>
#include <sqlite3.h>
#include <uv.h>

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <stb_image_resize2.h>

static size_t discard_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    (void)ptr;
    (void)userdata;
    return size * nmemb;
}

static void on_timer(uv_timer_t *handle) {
    int *fired = (int *)handle->data;
    *fired = 1;
    uv_close((uv_handle_t *)handle, NULL);
}

int main(void) {
    /* 1. libuv */
    uv_loop_t loop;
    if (uv_loop_init(&loop) != 0) {
        fprintf(stderr, "uv_loop_init failed\n");
        return 1;
    }
    uv_timer_t timer;
    int fired = 0;
    uv_timer_init(&loop, &timer);
    timer.data = &fired;
    uv_timer_start(&timer, on_timer, 1, 0);
    uv_run(&loop, UV_RUN_DEFAULT);
    if (uv_loop_close(&loop) != 0 || !fired) {
        fprintf(stderr, "libuv timer failed (fired=%d)\n", fired);
        return 1;
    }
    printf("libuv: %s\n", uv_version_string());

    /* 2. libcurl */
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        fprintf(stderr, "curl_global_init failed\n");
        return 1;
    }
    const curl_version_info_data *info = curl_version_info(CURLVERSION_NOW);
    printf("curl: %s (ssl=%s, nghttp2=%s, libz=%s)\n",
           info->version,
           info->ssl_version ? info->ssl_version : "none",
           info->nghttp2_version ? info->nghttp2_version : "none",
           info->libz_version ? info->libz_version : "none");
    if (!(info->features & CURL_VERSION_SSL)) {
        fprintf(stderr, "missing SSL\n");
        return 1;
    }
    if (!(info->features & CURL_VERSION_HTTP2) || !info->nghttp2_version) {
        fprintf(stderr, "missing HTTP2\n");
        return 1;
    }
    if (!(info->features & CURL_VERSION_LIBZ) || !info->libz_version) {
        fprintf(stderr, "missing LIBZ\n");
        return 1;
    }
    if (!(info->features & CURL_VERSION_IPV6)) {
        fprintf(stderr, "missing IPV6\n");
        return 1;
    }
    if (!(info->features & CURL_VERSION_ASYNCHDNS)) {
        fprintf(stderr, "missing ASYNCHDNS\n");
        return 1;
    }
#ifdef _WIN32
    if (!info->ssl_version || !strstr(info->ssl_version, "Schannel")) {
        fprintf(stderr, "expected Schannel on Windows, got %s\n",
                info->ssl_version ? info->ssl_version : "none");
        return 1;
    }
#else
    if (!info->ssl_version || !strstr(info->ssl_version, "mbedTLS")) {
        fprintf(stderr, "expected mbedTLS on POSIX, got %s\n",
                info->ssl_version ? info->ssl_version : "none");
        return 1;
    }
#endif
    CURL *easy = curl_easy_init();
    CURLM *multi = curl_multi_init();
    if (!easy || !multi) {
        fprintf(stderr, "curl handle init failed\n");
        return 1;
    }
    const char *url = getenv("SMOKE_HTTPS_URL");
    if (url && url[0] != '\0') {
        curl_easy_setopt(easy, CURLOPT_URL, url);
        curl_easy_setopt(easy, CURLOPT_USERAGENT, "locietta-bazel-registry-smoke/1.0");
        curl_easy_setopt(easy, CURLOPT_WRITEFUNCTION, discard_cb);
        curl_easy_setopt(easy, CURLOPT_ACCEPT_ENCODING, "");
        curl_easy_setopt(easy, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_2TLS);
        curl_easy_setopt(easy, CURLOPT_TIMEOUT, 15L);
        CURLcode rc = curl_easy_perform(easy);
        if (rc != CURLE_OK) {
            fprintf(stderr, "HTTPS probe failed: %s\n", curl_easy_strerror(rc));
            return 1;
        }
        long status = 0;
        long http_ver = 0;
        curl_easy_getinfo(easy, CURLINFO_RESPONSE_CODE, &status);
        curl_easy_getinfo(easy, CURLINFO_HTTP_VERSION, &http_ver);
        printf("https probe: status=%ld http_ver=%ld\n", status, http_ver);
        if (status != 200) {
            fprintf(stderr, "unexpected HTTPS status %ld\n", status);
            return 1;
        }
    }
    curl_multi_cleanup(multi);
    curl_easy_cleanup(easy);
    curl_global_cleanup();

    /* 3. sqlite3 */
    sqlite3 *db = NULL;
    if (sqlite3_open(":memory:", &db) != SQLITE_OK) {
        fprintf(stderr, "sqlite3_open failed\n");
        return 1;
    }
    char *errmsg = NULL;
    if (sqlite3_exec(db, "CREATE TABLE t(x INT); INSERT INTO t VALUES(42);", NULL, NULL, &errmsg) != SQLITE_OK) {
        fprintf(stderr, "sqlite3_exec failed: %s\n", errmsg ? errmsg : "");
        sqlite3_free(errmsg);
        return 1;
    }
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, "SELECT x FROM t;", -1, &stmt, NULL) != SQLITE_OK ||
        sqlite3_step(stmt) != SQLITE_ROW || sqlite3_column_int(stmt, 0) != 42) {
        fprintf(stderr, "sqlite3 query failed\n");
        return 1;
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    printf("sqlite3: %s\n", sqlite3_libversion());

    /* 4. stb (patched sRGB lookup) */
    unsigned char src[4 * 4 * 4];
    unsigned char dst[2 * 2 * 4];
    memset(src, 128, sizeof(src));
    if (!stbir_resize_uint8_srgb(src, 4, 4, 0, dst, 2, 2, 0, STBIR_RGBA)) {
        fprintf(stderr, "stbir_resize_uint8_srgb failed\n");
        return 1;
    }
    printf("stb: resized pixel[0]=%u\n", (unsigned)dst[0]);
    return 0;
}
