#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#define RR_TARGET_HOST "ns.rec.example"
#define RR_TARGET_DOMAIN "rec.example"
#include "../src/url_rewrite.h"

static int fails = 0;
static void expect_rewrite(const char *in, const char *want) {
    char out[2048];
    int r = rewrite_url(in, out, (int)sizeof(out));
    if (want) {
        if (!r || strcmp(out, want) != 0) {
            printf("FAIL rewrite(%s) = %s [%s], want %s\n", in, r ? out : "<none>", r ? "ok" : "no", want);
            fails++;
        }
    } else if (r) {
        printf("FAIL rewrite(%s) should not rewrite, got %s\n", in, out);
        fails++;
    }
}
static void expect_host(const char *url, const char *want) {
    char out[256];
    int r = extract_host_lower(url, out, (int)sizeof(out));
    if (!want) {
        if (r) { printf("FAIL host(%s) should fail, got %s\n", url, out); fails++; }
    } else if (!r || strcmp(out, want) != 0) {
        printf("FAIL host(%s) = %s, want %s\n", url, r ? out : "<none>", want);
        fails++;
    }
}
int main(void) {
    expect_rewrite("https://ns.rec.net/", "https://ns.rec.example/");
    expect_rewrite("https://ns.rec.net", "https://ns.rec.example");
    expect_rewrite("https://ns.rec.net/discovery?x=1&y=2#frag", "https://ns.rec.example/discovery?x=1&y=2#frag");
    expect_rewrite("http://ns.rec.net:8080/path", "http://ns.rec.example:8080/path");
    expect_rewrite("HTTPS://NS.REC.NET/Path", "HTTPS://ns.rec.example/Path");
    expect_rewrite("wss://ns.rec.net/ws", "wss://ns.rec.example/ws");
    expect_rewrite("https://foo.ns.rec.net/x", "https://foo.ns.rec.example/x");
    expect_rewrite("https://notns.rec.net/x", NULL);
    expect_rewrite("https://ns.rec.net.evil.com/x", NULL);
    expect_rewrite("https://api.rec.net/x", NULL);
    expect_rewrite("https://ns.rec.example/x", NULL);
    expect_rewrite("https://user@ns.rec.net/x", NULL);
    expect_rewrite("https://ns.rec.net@evil.com/x", NULL);
    expect_rewrite("/relative/ns.rec.net", NULL);
    expect_rewrite("ftp://ns.rec.net/x", NULL);
    expect_rewrite("", NULL);
    expect_rewrite(NULL, NULL);
    expect_rewrite("https://ns.rec.example/redirect?to=https://ns.rec.net", NULL);
    expect_rewrite("https://api.rec.example/api/versioncheck/v4?v=20260323.01",
                   "https://api.rec.example/api/versioncheck/v4?v=20260323.14");
    expect_rewrite("https://api.rec.example/api/versioncheck/v4?v=2026032301",
                   "https://api.rec.example/api/versioncheck/v4?v=20260323.14");
    expect_rewrite("https://api.rec.example/api/versioncheck/v4?v=20260323.14", NULL);
    expect_rewrite("https://ns.rec.net/x?v=20260305.01", "https://ns.rec.example/x?v=20260323.14");
    expect_host("https://ns.rec.example/a", "ns.rec.example");
    expect_host("https://NS.REC.EXAMPLE:443/a", "ns.rec.example");
    expect_host("https://foo.ns.rec.example/a", "foo.ns.rec.example");
    expect_host("https://ns.rec.net/a", "ns.rec.net");
    expect_host("not a url", NULL);
    char small[8];
    if (rewrite_url("https://ns.rec.net/a", small, (int)sizeof(small))) { printf("FAIL small buffer should reject\n"); fails++; }
    if (!host_is_target("ns.rec.example", (int)strlen("ns.rec.example")) ||
        host_is_target("evilrec.example", (int)strlen("evilrec.example")) ||
        !host_is_target("rec.example", (int)strlen("rec.example")) ||
        host_is_target("ns.rec.example.evil.com", (int)strlen("ns.rec.example.evil.com"))) {
        printf("FAIL rec.example host matching\n"); fails++;
    }
    if (!host_is_ns("ns.rec.net", 10) || !host_is_ns("a.ns.rec.net", 12) || host_is_ns("xns.rec.net", 12)) {
        printf("FAIL ns host matching\n"); fails++;
    }
    if (fails == 0) { printf("ALL URL TESTS PASSED\n"); return 0; }
    printf("%d failures\n", fails);
    return 1;
}
