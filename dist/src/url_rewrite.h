// URL/host rewriting helpers shared by RecRoomRedirect.c and the host test harness.
#pragma once

#ifndef RR_VERSION_SPOOF
#if defined(RR_BUILD_20260323) || defined(RR_BUILD_20250718)
// These are already the supported native builds; no version rewriting/spoofing.
#define RR_VERSION_SPOOF 0
#else
#define RR_VERSION_SPOOF 1
#endif
#endif

// Build-time configuration for the RecNet name-server override.
#ifndef RR_TARGET_HOST
#define RR_TARGET_HOST "ns.rec.net"
#endif
#ifndef RR_TARGET_DOMAIN
#define RR_TARGET_DOMAIN "rec.net"
#endif
// Optional DNS target for Photon's name-server/region hosts (empty = disabled).
#ifndef RR_PHOTON_HOST
#define RR_PHOTON_HOST ""
#endif
#define RR_TARGET_URL "https://" RR_TARGET_HOST

static char lower_ascii(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static int ci_equal_n(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) {
        if (lower_ascii(a[i]) != lower_ascii(b[i])) {
            return 0;
        }
    }
    return 1;
}

// Host must be exactly ns.rec.net or a dot-separated subdomain of it.
static int host_is_ns(const char *host, int len) {
    const char *dom = "ns.rec.net";
    const int dl = 10;
    if (len == dl) {
        return ci_equal_n(host, dom, dl);
    }
    if (len > dl + 1 && host[len - dl - 1] == '.') {
        return ci_equal_n(host + len - dl, dom, dl);
    }
    return 0;
}

// True for the configured server service domain (or a subdomain of it).
static int host_is_target(const char *host, int len) {
    const char *dom = RR_TARGET_DOMAIN;
    const int dl = (int)strlen(dom);
    if (dl <= 0) {
        return 0;
    }
    if (len == dl) {
        return ci_equal_n(host, dom, dl);
    }
    if (len > dl + 1 && host[len - dl - 1] == '.') {
        return ci_equal_n(host + len - dl, dom, dl);
    }
    return 0;
}

// Photon's own name-server/region hostnames (ns.exitgames.com etc.). When a
// Photon target is configured these are all sent to that host at the DNS layer.
static int host_contains_ci(const char *host, int len, const char *needle) {
    int nl = (int)strlen(needle);
    if (nl <= 0 || len < nl) {
        return 0;
    }
    for (int i = 0; i + nl <= len; i++) {
        if (ci_equal_n(host + i, needle, nl)) {
            return 1;
        }
    }
    return 0;
}

static int host_is_photon(const char *host, int len) {
    if (!RR_PHOTON_HOST[0]) {
        return 0;
    }
    return host_contains_ci(host, len, "exitgames") ||
           host_contains_ci(host, len, "photonengine") ||
           host_contains_ci(host, len, "photonindustries");
}

// Replace a host that is ns.rec.net / *.ns.rec.net with the configured server
// name-server host. Returns 1 when replaced.
static int rewrite_host(const char *host, int len, char *out, int outsz) {
    const int dl = 10; // "ns.rec.net"
    if (!host_is_ns(host, len)) {
        return 0;
    }
    const char *to = RR_TARGET_HOST;
    int tolen = (int)strlen(to);
    if (tolen <= 0) {
        return 0;
    }
    if (len == dl) {
        if (tolen + 1 > outsz) {
            return 0;
        }
        memcpy(out, to, (unsigned long)tolen + 1);
        return 1;
    }
    // foo.ns.rec.net -> foo.<target-host>  (keep the subdomain prefix)
    int prefix = len - dl;
    if (prefix + tolen + 1 > outsz) {
        return 0;
    }
    memcpy(out, host, (unsigned long)prefix);
    memcpy(out + prefix, to, (unsigned long)tolen + 1);
    return 1;
}

// Map Photon hostnames to the configured Photon target. Returns 1 if replaced.
static int rewrite_photon_host(const char *host, int len, char *out, int outsz) {
    if (!host_is_photon(host, len)) {
        return 0;
    }
    const char *to = RR_PHOTON_HOST;
    int tolen = (int)strlen(to);
    if (tolen <= 0 || tolen + 1 > outsz) {
        return 0;
    }
    if (len == tolen && ci_equal_n(host, to, tolen)) {
        return 0;
    }
    memcpy(out, to, (unsigned long)tolen + 1);
    return 1;
}

// Extract scheme://authority end. Returns 0 if not an absolute hierarchical URL.
static int url_authority(const char *url, int *scheme_len, int *auth_start, int *auth_end) {
    int i = 0;
    while (url[i] && url[i] != ':' && i < 16) {
        i++;
    }
    if (i < 2 || i >= 16 || url[i] != ':' || url[i + 1] != '/' || url[i + 2] != '/') {
        return 0;
    }
    int a = i + 3;
    int e = a;
    while (url[e] && url[e] != '/' && url[e] != '?' && url[e] != '#') {
        e++;
        if (e - a > 255) {
            return 0;
        }
    }
    *scheme_len = i;
    *auth_start = a;
    *auth_end = e;
    return 1;
}

// Rewrite any absolute http(s)/ws(s) URL whose host is ns.rec.net (or a
// subdomain) to ns.recroom.net, preserving scheme, port, path, query and
// fragment. Userinfo is deliberately left untouched (returns 0).
static int rewrite_host_url(const char *url, char *out, int outsz) {
    if (!url || !url[0]) {
        return 0;
    }
    int scheme_len = 0, a = 0, e = 0;
    if (!url_authority(url, &scheme_len, &a, &e)) {
        return 0;
    }
    // Supported schemes only.
    if (!((scheme_len == 5 && ci_equal_n(url, "https", 5)) ||
          (scheme_len == 4 && ci_equal_n(url, "http", 4)) ||
          (scheme_len == 3 && ci_equal_n(url, "wss", 3)) ||
          (scheme_len == 2 && ci_equal_n(url, "ws", 2)))) {
        return 0;
    }
    int at = -1;
    for (int i = a; i < e; i++) {
        if (url[i] == '@') {
            at = i;
        }
    }
    if (at >= 0) {
        return 0;
    }
    int colon = -1;
    for (int i = a; i < e; i++) {
        if (url[i] == ':') {
            colon = i;
            break;
        }
    }
    int host_len = (colon >= 0 ? colon : e) - a;
    if (host_len <= 0 || host_len > 200) {
        return 0;
    }
    char newhost[256];
    if (!rewrite_host(url + a, host_len, newhost, (int)sizeof(newhost))) {
        return 0;
    }
    int pos = 0;
    // scheme://
    if (pos + a > outsz - 1) {
        return 0;
    }
    memcpy(out + pos, url, (unsigned long)a);
    pos += a;
    int nh_len = (int)strlen(newhost);
    if (pos + nh_len >= outsz) {
        return 0;
    }
    memcpy(out + pos, newhost, (unsigned long)nh_len);
    pos += nh_len;
    // optional :port
    if (colon >= 0) {
        int plen = e - colon;
        if (pos + plen >= outsz) {
            return 0;
        }
        memcpy(out + pos, url + colon, (unsigned long)plen);
        pos += plen;
    }
    int rest = (int)strlen(url + e);
    if (pos + rest >= outsz) {
        return 0;
    }
    memcpy(out + pos, url + e, (unsigned long)rest + 1);
    return 1;
}

#if RR_VERSION_SPOOF
// Replace every supported version string emitted by the client with the
// supported 2026 build 20260323.14 (8-digit form 20260323). Longest patterns
// first so "20260323.01" is not partially matched as "20260323".
static const char *const OLD_VERSION_PATS[] = {
    "20260323.01", "20260305.01", "20260205.01",
    "2026032301", "2026030501", "2026020501",
    "20260305", "20260205",
};
static const char *const NEW_VERSION_REPS[] = {
    "20260323.14", "20260323.14", "20260323.14",
    "20260323.14", "20260323.14", "20260323.14",
    "20260323", "20260323",
};
#define OLD_VERSION_PAT_COUNT ((int)(sizeof(OLD_VERSION_PATS) / sizeof(OLD_VERSION_PATS[0])))

static int rewrite_version_patterns(const char *in, char *out, int outsz) {
    if (!in || outsz <= 0) {
        return 0;
    }
    int pos = 0, changed = 0;
    for (int i = 0; in[i] && pos < outsz - 1;) {
        int matched = 0;
        for (int p = 0; p < OLD_VERSION_PAT_COUNT; p++) {
            int plen = (int)strlen(OLD_VERSION_PATS[p]);
            int k = 0;
            while (k < plen && in[i + k] && in[i + k] == OLD_VERSION_PATS[p][k]) {
                k++;
            }
            if (k == plen) {
                int rlen = (int)strlen(NEW_VERSION_REPS[p]);
                if (pos + rlen >= outsz) {
                    out[pos] = '\0';
                    return changed;
                }
                for (int r = 0; r < rlen; r++) {
                    out[pos++] = NEW_VERSION_REPS[p][r];
                }
                i += plen;
                matched = 1;
                changed = 1;
                break;
            }
        }
        if (!matched) {
            out[pos++] = in[i++];
        }
    }
    out[pos] = '\0';
    return changed;
}

static int url_has_old_version(const char *url) {
    if (!url) {
        return 0;
    }
    for (int p = 0; p < OLD_VERSION_PAT_COUNT; p++) {
        const char *pat = OLD_VERSION_PATS[p];
        int plen = (int)strlen(pat);
        for (int i = 0; url[i]; i++) {
            int k = 0;
            while (k < plen && url[i + k] && url[i + k] == pat[k]) {
                k++;
            }
            if (k == plen) {
                return 1;
            }
        }
    }
    return 0;
}
#endif // RR_VERSION_SPOOF

// Rewrite both the ns.rec.net host (when present) and any old client version
// string anywhere in the URL (query parameters such as versioncheck?v=).
static int rewrite_url(const char *url, char *out, int outsz) {
    if (!url || !url[0] || outsz <= 0) {
        return 0;
    }
    char tmp[4096];
    int host_changed = rewrite_host_url(url, tmp, (int)sizeof(tmp));
    if (!host_changed) {
        int i = 0;
        for (; url[i] && i < (int)sizeof(tmp) - 1; i++) {
            tmp[i] = url[i];
        }
        tmp[i] = '\0';
    }
    int tlen = (int)strlen(tmp);
    if (tlen + 1 > outsz) {
        out[0] = '\0';
        return 0;
    }
#if RR_VERSION_SPOOF
    int ver_changed = rewrite_version_patterns(tmp, out, outsz);
    if (tlen + 64 >= outsz) { // version replacements make the string longer; require headroom
        out[0] = '\0';
        return 0;
    }
    return host_changed || ver_changed;
#else
    memcpy(out, tmp, (unsigned long)tlen + 1);
    return host_changed;
#endif
}

// Lowercase host from an absolute URL, without port/userinfo.
static int extract_host_lower(const char *url, char *out, int outsz) {
    int scheme_len = 0, a = 0, e = 0;
    if (!url_authority(url, &scheme_len, &a, &e)) {
        return 0;
    }
    for (int i = a; i < e; i++) {
        if (url[i] == '@') {
            a = i + 1;
        }
    }
    int colon = -1;
    for (int i = a; i < e; i++) {
        if (url[i] == ':') {
            colon = i;
            break;
        }
    }
    int len = (colon >= 0 ? colon : e) - a;
    if (len <= 0 || len >= outsz) {
        return 0;
    }
    for (int i = 0; i < len; i++) {
        out[i] = lower_ascii(url[a + i]);
    }
    out[len] = '\0';
    return 1;
}
