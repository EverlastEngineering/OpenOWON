/* esp32/lib/relcheck: the Link's check for new releases (issue #40). The
 * manifest is the shared spec in issue #40; these are its rules. */
#include <unity.h>
#include <stdio.h>
#include <string.h>

#include "mupd.h"
#include "relcheck.h"

void setUp(void) {}
void tearDown(void) {}

#define SHA_A "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define SHA_B "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210"

/* The spec's example, keys and all. */
static const char *GOOD =
    "{\n"
    "  \"format\": 1,\n"
    "  \"version\": \"0.2.2\",\n"
    "  \"tag\": \"v0.2.2\",\n"
    "  \"date\": \"2026-12-12\",\n"
    "  \"notes\": \"https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.2\",\n"
    "  \"files\": {\n"
    "    \"meter\":             {\"name\": \"OpenOWON-0.2.2-xdm1241.bin\",            \"size\": 183524,  \"sha256\": \"" SHA_A "\"},\n"
    "    \"link-update\":       {\"name\": \"OpenOWON-Link-0.2.2-c3-update.bin\",     \"size\": 1092976, \"sha256\": \"" SHA_B "\"},\n"
    "    \"link-full\":         {\"name\": \"OpenOWON-Link-0.2.2-c3-full.bin\",       \"size\": 1224048, \"sha256\": \"" SHA_A "\"},\n"
    "    \"installer-windows\": {\"name\": \"OpenOWON-Installer-0.2.2-windows.exe\",  \"size\": 0, \"sha256\": \"" SHA_A "\"},\n"
    "    \"installer-macos\":   {\"name\": \"OpenOWON-Installer-0.2.2-macos.zip\",    \"size\": 0, \"sha256\": \"" SHA_A "\"},\n"
    "    \"installer-linux\":   {\"name\": \"OpenOWON-Installer-0.2.2-linux.tar.gz\", \"size\": 0, \"sha256\": \"" SHA_A "\"}\n"
    "  }\n"
    "}\n";

static bool parse(const char *j, rc_manifest_t *m, char *why)
{
    return rc_parse(j, strlen(j), m, why, 100);
}

static void test_the_spec_example_reads(void)
{
    rc_manifest_t m;
    char why[100] = "";
    TEST_ASSERT_TRUE_MESSAGE(parse(GOOD, &m, why), why);
    TEST_ASSERT_EQUAL_STRING("0.2.2", m.version);
    TEST_ASSERT_EQUAL_STRING("v0.2.2", m.tag);
    TEST_ASSERT_EQUAL_STRING("2026-12-12", m.date);
    TEST_ASSERT_EQUAL_STRING("https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.2", m.notes);
    TEST_ASSERT_TRUE(m.file[RC_METER].ok);
    TEST_ASSERT_EQUAL_STRING("OpenOWON-0.2.2-xdm1241.bin", m.file[RC_METER].name);
    TEST_ASSERT_EQUAL_UINT32(183524, m.file[RC_METER].size);
    TEST_ASSERT_EQUAL_STRING(SHA_A, m.file[RC_METER].sha256);
    TEST_ASSERT_TRUE(m.file[RC_LINK].ok);
    TEST_ASSERT_EQUAL_STRING("OpenOWON-Link-0.2.2-c3-update.bin", m.file[RC_LINK].name);
    TEST_ASSERT_EQUAL_UINT32(1092976, m.file[RC_LINK].size);
    TEST_ASSERT_EQUAL_STRING(SHA_B, m.file[RC_LINK].sha256);
}

/* Key order is free, unknown keys (nested ones too) are skipped, and a
 * "version" inside something else is not the release's. */
static void test_order_and_unknown_keys(void)
{
    const char *j =
        "{\"files\":{\"meter\":{\"sha256\":\"" SHA_A "\",\"size\":1000,\"name\":\"m.bin\",\"extra\":[1,{\"a\":null}]}},"
        "\"later\":{\"version\":\"9.9.9\",\"format\":2},\"list\":[\"x\",true,false,null,-1.5e3],"
        "\"tag\":\"v0.3.0\",\"version\":\"0.3.0-rc2\",\"format\":1,\"esc\":\"a\\\"b\\\\c\\u00e9\"}";
    rc_manifest_t m;
    char why[100] = "";
    TEST_ASSERT_TRUE_MESSAGE(parse(j, &m, why), why);
    TEST_ASSERT_EQUAL_STRING("0.3.0-rc2", m.version);
    TEST_ASSERT_TRUE(m.file[RC_METER].ok);
    TEST_ASSERT_EQUAL_STRING("m.bin", m.file[RC_METER].name);
    TEST_ASSERT_FALSE(m.file[RC_LINK].ok);
    TEST_ASSERT_EQUAL_STRING("", m.notes);
    TEST_ASSERT_EQUAL_STRING("", m.date);
    /* upper-case hex is read, and kept lower-case */
    char u[400];
    snprintf(u, sizeof u, "{\"format\":1,\"version\":\"1.0.0\",\"tag\":\"v1.0.0\",\"files\":{\"meter\":"
             "{\"name\":\"a.bin\",\"size\":5,\"sha256\":\"0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF\"}}}");
    TEST_ASSERT_TRUE(parse(u, &m, why));
    TEST_ASSERT_EQUAL_STRING(SHA_A, m.file[RC_METER].sha256);
}

static void refused(const char *j, const char *what)
{
    rc_manifest_t m;
    char why[100] = "";
    TEST_ASSERT_FALSE_MESSAGE(parse(j, &m, why), what);
    TEST_ASSERT_TRUE_MESSAGE(why[0], what);
}

static void test_wrong_format_is_refused(void)
{
    refused("{\"format\":2,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"}", "format 2");
    refused("{\"format\":\"1\",\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"}", "format as a string");
    refused("{\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"}", "no format");
    refused("{\"format\":1,\"tag\":\"v0.2.2\"}", "no version");
    refused("{\"format\":1,\"version\":\"0.2\",\"tag\":\"v0.2\"}", "unreadable version");
    refused("{\"format\":1,\"version\":\"0.2.2\"}", "no tag");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"../v0.2.2\"}", "a tag that is a path");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v 0.2.2\"}", "a tag with a space");
    refused("", "empty");
    refused("<html>Not Found</html>", "an error page");
    refused("[1,2]", "an array");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"", "cut short");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"} trailing", "something after it");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"x\":[[[[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]]]}", "nested too deep");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"x\":tru}", "a bad literal");
    refused("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"x\":\"a\nb\"}", "a raw newline in a string");
    /* too long to be a manifest */
    static char big[RC_BODY_MAX + 10];
    memset(big, ' ', sizeof big - 1);
    const char *head = "{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"}";
    memcpy(big, head, strlen(head));
    big[sizeof big - 1] = 0;
    refused(big, "over RC_BODY_MAX");
}

/* Any file may be missing: offer only what's there. */
static void test_missing_files(void)
{
    rc_manifest_t m;
    char why[100] = "";
    TEST_ASSERT_TRUE(parse("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\"}", &m, why));
    TEST_ASSERT_FALSE(m.file[RC_METER].ok);
    TEST_ASSERT_FALSE(m.file[RC_LINK].ok);
    TEST_ASSERT_TRUE(parse("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"files\":{}}", &m, why));
    TEST_ASSERT_FALSE(m.file[RC_METER].ok);
    TEST_ASSERT_TRUE(parse("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"files\":"
                           "{\"link-update\":{\"name\":\"l.bin\",\"size\":9,\"sha256\":\"" SHA_B "\"}}}", &m, why));
    TEST_ASSERT_FALSE(m.file[RC_METER].ok);
    TEST_ASSERT_TRUE(m.file[RC_LINK].ok);
    rc_offer_t o = rc_offer(&m, "link-0.2.1", "OWON,XDM1241,1,OpenOWON-0.2.1");
    TEST_ASSERT_TRUE(o.link);
    TEST_ASSERT_FALSE_MESSAGE(o.meter, "no meter file: no meter offer");
}

/* A bad file is left out, the rest stand. */
static void test_bad_files_are_left_out(void)
{
    const char *bad[] = {
        "{\"name\":\"../evil.bin\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a/b.bin\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a b.bin\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"..\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a%2fb.bin\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a\\u002fb.bin\",\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a.bin\",\"size\":0,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a.bin\",\"size\":-5,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a.bin\",\"size\":1.5,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a.bin\",\"size\":\"9\",\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a.bin\",\"size\":262145,\"sha256\":\"" SHA_A "\"}",          /* over the meter partition */
        "{\"name\":\"a.bin\",\"size\":99999999999,\"sha256\":\"" SHA_A "\"}",
        "{\"name\":\"a.bin\",\"size\":9,\"sha256\":\"0123\"}",
        "{\"name\":\"a.bin\",\"size\":9,\"sha256\":\"" SHA_A "0\"}",
        "{\"name\":\"a.bin\",\"size\":9,\"sha256\":\"g123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}",
        "{\"name\":\"a.bin\",\"size\":9}",
        "{\"size\":9,\"sha256\":\"" SHA_A "\"}",
        "\"a.bin\"",
        "{\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"size\":9,\"sha256\":\"" SHA_A "\"}",   /* 64 */
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        char j[600], why[100] = "";
        snprintf(j, sizeof j, "{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"files\":{\"meter\":%s,"
                 "\"link-update\":{\"name\":\"l.bin\",\"size\":9,\"sha256\":\"" SHA_B "\"}}}", bad[i]);
        rc_manifest_t m;
        TEST_ASSERT_TRUE_MESSAGE(parse(j, &m, why), bad[i]);
        TEST_ASSERT_FALSE_MESSAGE(m.file[RC_METER].ok, bad[i]);
        TEST_ASSERT_TRUE_MESSAGE(m.file[RC_LINK].ok, bad[i]);
    }
    /* a Link update may be bigger than a meter image, up to an OTA slot */
    char j[400], why[100];
    rc_manifest_t m;
    snprintf(j, sizeof j, "{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"files\":{\"link-update\":"
             "{\"name\":\"l.bin\",\"size\":1572864,\"sha256\":\"" SHA_B "\"}}}");
    TEST_ASSERT_TRUE(parse(j, &m, why));
    TEST_ASSERT_TRUE(m.file[RC_LINK].ok);
    snprintf(j, sizeof j, "{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"files\":{\"link-update\":"
             "{\"name\":\"l.bin\",\"size\":1572865,\"sha256\":\"" SHA_B "\"}}}");
    TEST_ASSERT_TRUE(parse(j, &m, why));
    TEST_ASSERT_FALSE(m.file[RC_LINK].ok);
}

/* notes only as an http(s) link: the page puts it in an href */
static void test_notes_only_as_a_web_link(void)
{
    rc_manifest_t m;
    char why[100];
    TEST_ASSERT_TRUE(parse("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"notes\":\"javascript:alert(1)\"}", &m, why));
    TEST_ASSERT_EQUAL_STRING("", m.notes);
    TEST_ASSERT_TRUE(parse("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"notes\":\"https://x/\\\"><b>\"}", &m, why));
    TEST_ASSERT_EQUAL_STRING("", m.notes);
    TEST_ASSERT_TRUE(parse("{\"format\":1,\"version\":\"0.2.2\",\"tag\":\"v0.2.2\",\"notes\":\"https:\\/\\/x\\/n\",\"date\":\"<b>\"}", &m, why));
    TEST_ASSERT_EQUAL_STRING("https://x/n", m.notes);
    TEST_ASSERT_EQUAL_STRING("", m.date);
}

static int cmp(const char *a, const char *b)
{
    rc_ver_t x, y;
    TEST_ASSERT_TRUE_MESSAGE(rc_ver(a, &x), a);
    TEST_ASSERT_TRUE_MESSAGE(rc_ver(b, &y), b);
    int c = rc_ver_cmp(&x, &y);
    return c < 0 ? -1 : c > 0;
}

/* The spec: x.y.z first; a release beats its rcs; rcs by number. */
static void test_versions_compare(void)
{
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.2", "0.2.1"));
    TEST_ASSERT_EQUAL_INT(-1, cmp("0.2.1", "0.2.2"));
    TEST_ASSERT_EQUAL_INT(0, cmp("0.2.1", "0.2.1"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.10.0", "0.9.9"));
    TEST_ASSERT_EQUAL_INT(1, cmp("1.0.0", "0.99.99"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.10", "0.2.9"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.2", "0.2.2-rc3"));
    TEST_ASSERT_EQUAL_INT(-1, cmp("0.2.2-rc3", "0.2.2"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.2-rc10", "0.2.2-rc9"));
    TEST_ASSERT_EQUAL_INT(0, cmp("0.2.2-rc2", "0.2.2-rc2"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.2-rc1", "0.2.1"));
    TEST_ASSERT_EQUAL_INT(-1, cmp("0.2.1", "0.2.2-rc1"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.2-rc1", "0.2.2-rc0"));
    /* the prefixes */
    TEST_ASSERT_EQUAL_INT(0, cmp("link-0.2.1", "0.2.1"));
    TEST_ASSERT_EQUAL_INT(0, cmp("OpenOWON-0.2.1", "0.2.1"));
    TEST_ASSERT_EQUAL_INT(0, cmp("openowon-0.2.1", "LINK-0.2.1"));
    TEST_ASSERT_EQUAL_INT(1, cmp("0.2.1", "link-0.2.0-rc9"));
}

static void test_unparsable_versions(void)
{
    const char *no[] = { "", "0.2", "0.2.", "0.2.1.4", "v0.2.1", "0.2.1-beta", "0.2.1-rc", "0.2.1-rcx", "0.2.1-rc1x",
                         "0.2.1 ", " 0.2.1", "a.b.c", "0..1", "-0.2.1", "0.2.-1", "99999.0.0", "0.2.1+1a2b3c4d",
                         "link-", "OpenOWON-", "XDM1241-OPEN-0.1.0", "link-link-0.2.1", "OWON,XDM1241,1,OpenOWON-0.2.1" };
    rc_ver_t v;
    for (size_t i = 0; i < sizeof no / sizeof no[0]; i++) TEST_ASSERT_FALSE_MESSAGE(rc_ver(no[i], &v), no[i]);
    TEST_ASSERT_FALSE(rc_ver(NULL, &v));
    /* never "older": nothing is offered either way */
    TEST_ASSERT_FALSE(rc_newer("0.2.2", "link-0.2.1-dirty"));
    TEST_ASSERT_FALSE(rc_newer("0.2.2", ""));
    TEST_ASSERT_FALSE(rc_newer("garbage", "0.2.1"));
    TEST_ASSERT_TRUE(rc_newer("0.2.2", "link-0.2.1"));
    TEST_ASSERT_FALSE(rc_newer("0.2.1", "link-0.2.1"));
    TEST_ASSERT_FALSE(rc_newer("0.2.1", "link-0.2.2-rc1"));
    TEST_ASSERT_TRUE(rc_newer("0.2.2", "link-0.2.2-rc1"));
}

static void test_meter_version_from_idn(void)
{
    char v[24];
    TEST_ASSERT_TRUE(rc_idn_version("OWON,XDM1241,1234567,OpenOWON-0.2.1", v, sizeof v));
    TEST_ASSERT_EQUAL_STRING("OpenOWON-0.2.1", v);
    TEST_ASSERT_TRUE(rc_idn_version("OWON,XDM1041,0,OpenOWON-0.2.2-rc1\r\n", v, sizeof v));
    TEST_ASSERT_EQUAL_STRING("OpenOWON-0.2.2-rc1", v);
    TEST_ASSERT_FALSE_MESSAGE(rc_idn_version("OWON,XDM1241,2307121,V4.9.1,1", v, sizeof v), "stock");
    TEST_ASSERT_FALSE(rc_idn_version("OWON,XDM1241,0,XDM1241-OPEN", v, sizeof v));
    TEST_ASSERT_FALSE(rc_idn_version("", v, sizeof v));
    TEST_ASSERT_FALSE(rc_idn_version(NULL, v, sizeof v));
}

static void test_what_is_offered(void)
{
    rc_manifest_t m;
    char why[100];
    TEST_ASSERT_TRUE(parse(GOOD, &m, why));                   /* 0.2.2 */
    rc_offer_t o = rc_offer(&m, "link-0.2.1", "OWON,XDM1241,1,OpenOWON-0.2.1");
    TEST_ASSERT_TRUE(o.link && o.meter);
    o = rc_offer(&m, "link-0.2.2", "OWON,XDM1241,1,OpenOWON-0.2.1");
    TEST_ASSERT_TRUE(!o.link && o.meter);
    o = rc_offer(&m, "link-0.2.2", "OWON,XDM1241,1,OpenOWON-0.2.2");
    TEST_ASSERT_TRUE(!o.link && !o.meter);
    o = rc_offer(&m, "link-0.2.3-rc1", "OWON,XDM1241,1,OpenOWON-0.2.3-rc1");
    TEST_ASSERT_TRUE_MESSAGE(!o.link && !o.meter, "an RC newer than the release: nothing");
    o = rc_offer(&m, "link-0.2.2-rc4", "OWON,XDM1241,2307121,V4.9.1");
    TEST_ASSERT_TRUE_MESSAGE(o.link && !o.meter, "stock on the meter: nothing for it");
    o = rc_offer(&m, "link-0.2.1", "");
    TEST_ASSERT_TRUE_MESSAGE(o.link && !o.meter, "no meter");
}

static void test_developer_urls(void)
{
    TEST_ASSERT_TRUE(rc_url_ok(""));
    TEST_ASSERT_TRUE(rc_url_ok(RC_URL_DEFAULT));
    TEST_ASSERT_TRUE(rc_url_ok("http://192.168.1.20:8000/openowon-release.json"));
    TEST_ASSERT_TRUE(rc_url_ok("https://example.com/rc/openowon-release.json"));
    const char *no[] = { "ftp://x/y", "http://", "https://", "file:///etc/passwd", "javascript:alert(1)",
                         "http://a b/c", "http://x/\"", "http://x/<b>", "192.168.1.20:8000/m.json", "HTTP//x" };
    for (size_t i = 0; i < sizeof no / sizeof no[0]; i++) TEST_ASSERT_FALSE_MESSAGE(rc_url_ok(no[i]), no[i]);
    char longer[RC_URL_MAX + 2];
    memset(longer, 'a', sizeof longer - 1);
    memcpy(longer, "http://", 7);
    longer[sizeof longer - 1] = 0;
    TEST_ASSERT_FALSE(rc_url_ok(longer));
}

static void test_file_urls(void)
{
    char u[RC_URL_MAX + 80];
    TEST_ASSERT_TRUE(rc_file_url("", "v0.2.2", "OpenOWON-0.2.2-xdm1241.bin", u, sizeof u));
    TEST_ASSERT_EQUAL_STRING("https://github.com/halucinatedhex/OpenOWON/releases/download/v0.2.2/OpenOWON-0.2.2-xdm1241.bin", u);
    TEST_ASSERT_TRUE(rc_file_url(RC_URL_DEFAULT, "v0.2.2", "a.bin", u, sizeof u));
    TEST_ASSERT_EQUAL_STRING("https://github.com/halucinatedhex/OpenOWON/releases/download/v0.2.2/a.bin", u);
    /* a test server: the manifest's directory, the tag unused */
    TEST_ASSERT_TRUE(rc_file_url("http://192.168.1.20:8000/rc/openowon-release.json", "v0.2.3-rc1", "a.bin", u, sizeof u));
    TEST_ASSERT_EQUAL_STRING("http://192.168.1.20:8000/rc/a.bin", u);
    TEST_ASSERT_TRUE(rc_file_url("http://192.168.1.20:8000/openowon-release.json?x=1", "v1", "a.bin", u, sizeof u));
    TEST_ASSERT_EQUAL_STRING("http://192.168.1.20:8000/a.bin", u);
    TEST_ASSERT_TRUE(rc_file_url("http://192.168.1.20:8000", "v1", "a.bin", u, sizeof u));
    TEST_ASSERT_EQUAL_STRING("http://192.168.1.20:8000/a.bin", u);
    TEST_ASSERT_FALSE(rc_file_url("", "v0.2.2", "../a.bin", u, sizeof u));
    TEST_ASSERT_FALSE(rc_file_url("", "../../x", "a.bin", u, sizeof u));
    TEST_ASSERT_FALSE(rc_file_url("ftp://x/m.json", "v1", "a.bin", u, sizeof u));
    char small[20];
    TEST_ASSERT_FALSE(rc_file_url("", "v0.2.2", "a.bin", small, sizeof small));
}

/* Only when asked (issue #51): nothing is ever due without a Check now;
 * with one, HTTPS waits up to RC_CLOCK_WAIT_S for the clock, then fails in
 * words, as it does with no network or an install running. */
static void test_nothing_is_due_unless_asked(void)
{
    rc_sched_t s = { .net = true, .clock = true, .tls = true };
    for (uint32_t t = 0; t < 3 * 24 * 3600u; t += 1800)
        TEST_ASSERT_EQUAL_INT_MESSAGE(RC_IDLE, rc_step(&s, t), "no request: never, however long the Link runs");
    s.net = false; s.clock = false;
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_IDLE, rc_step(&s, 10), "not when the network comes up");
    s.busy = true;
    TEST_ASSERT_EQUAL_INT(RC_IDLE, rc_step(&s, 10));
}

static void test_check_now(void)
{
    rc_sched_t s = { .asked = true, .asked_at = 100, .net = true, .clock = true, .tls = true };
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_CHECK, rc_step(&s, 100), "a clock: at once");
    s.clock = false;
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_WAIT_CLOCK, rc_step(&s, 100), "no clock: HTTPS waits for SNTP");
    TEST_ASSERT_EQUAL_INT(RC_WAIT_CLOCK, rc_step(&s, 100 + RC_CLOCK_WAIT_S - 1));
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_NO_CLOCK, rc_step(&s, 100 + RC_CLOCK_WAIT_S), "but not for long");
    s.tls = false;
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_CHECK, rc_step(&s, 100), "a developer's http:// manifest needs no clock");
    s.tls = true; s.clock = true; s.net = false;
    TEST_ASSERT_EQUAL_INT(RC_NO_NET, rc_step(&s, 100));
    s.net = true; s.busy = true;
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_BUSY, rc_step(&s, 100), "never during an install");
    s = (rc_sched_t){ .asked = true, .asked_at = 0xFFFFFFF8u, .net = true, .tls = true };
    TEST_ASSERT_EQUAL_INT_MESSAGE(RC_WAIT_CLOCK, rc_step(&s, 2), "wraps");
    TEST_ASSERT_EQUAL_INT(RC_NO_CLOCK, rc_step(&s, 0xFFFFFFF8u + RC_CLOCK_WAIT_S));

    TEST_ASSERT_NOT_NULL(strstr(rc_step_why(RC_NO_CLOCK), "clock"));
    TEST_ASSERT_NOT_NULL(strstr(rc_step_why(RC_NO_NET), "network"));
    TEST_ASSERT_NOT_NULL(strstr(rc_step_why(RC_BUSY), "install"));
    TEST_ASSERT_EQUAL_STRING("", rc_step_why(RC_CHECK));
    TEST_ASSERT_TRUE(rc_url_tls(""));
    TEST_ASSERT_TRUE(rc_url_tls("https://192.168.1.20/m.json"));
    TEST_ASSERT_FALSE(rc_url_tls("http://192.168.1.20:8000/openowon-release.json"));
}

/* The glue has no timer of its own and no on/off setting: the worker runs
 * only from a request (Check now, an install). */
static void test_the_glue_checks_only_when_asked(void)
{
    FILE *f = fopen("esp32/src/release.c", "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "run from the repository root");
    char line[512];
    while (fgets(line, sizeof line, f)) {
        TEST_ASSERT_NULL_MESSAGE(strstr(line, "esp_timer_create"), line);
        TEST_ASSERT_NULL_MESSAGE(strstr(line, "\"relchk\""), line);
    }
    fclose(f);
}

/* ---- one-click installs (issue #41) ------------------------------------------- */

/* A file as the manifest describes it, with the real SHA-256 of `data`. */
static rc_file_t file_of(const uint8_t *data, size_t n)
{
    rc_file_t f = { .ok = true, .size = (uint32_t)n };
    snprintf(f.name, sizeof f.name, "OpenOWON-9.9.9-xdm1241.bin");
    uint8_t h[32];
    mupd_sha256(data, n, h);
    for (int i = 0; i < 32; i++) snprintf(f.sha256 + 2 * i, 3, "%02x", h[i]);
    return f;
}

static void test_a_download_must_match_size_and_sha(void)
{
    static uint8_t d[5000];
    for (size_t i = 0; i < sizeof d; i++) d[i] = (uint8_t)(i * 31 + 1);
    rc_file_t f = file_of(d, sizeof d);
    rc_dl_t dl;
    char why[120] = "";

    rc_dl_begin(&dl, &f);                         /* in uneven chunks: good */
    for (size_t i = 0; i < sizeof d; i += 1000) TEST_ASSERT_TRUE(rc_dl_feed(&dl, d + i, i + 1000 <= sizeof d ? 1000 : sizeof d - i));
    TEST_ASSERT_EQUAL_UINT32(sizeof d, dl.got);
    TEST_ASSERT_TRUE_MESSAGE(rc_dl_end(&dl, why, sizeof why), why);

    rc_dl_begin(&dl, &f);                         /* short */
    TEST_ASSERT_TRUE(rc_dl_feed(&dl, d, sizeof d - 1));
    TEST_ASSERT_FALSE(rc_dl_end(&dl, why, sizeof why));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(why, "4999"), why);

    rc_dl_begin(&dl, &f);                         /* more than the manifest says: refused at once */
    TEST_ASSERT_TRUE(rc_dl_feed(&dl, d, sizeof d));
    TEST_ASSERT_FALSE(rc_dl_feed(&dl, d, 1));
    TEST_ASSERT_FALSE(rc_dl_end(&dl, why, sizeof why));

    rc_dl_begin(&dl, &f);                         /* one byte different: the hash */
    d[2500] ^= 0x40;
    TEST_ASSERT_TRUE(rc_dl_feed(&dl, d, sizeof d));
    TEST_ASSERT_FALSE(rc_dl_end(&dl, why, sizeof why));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(why, "SHA-256"), why);
    d[2500] ^= 0x40;

    rc_file_t bad = f;                            /* a wrong hash in the manifest */
    bad.sha256[10] = bad.sha256[10] == '0' ? '1' : '0';
    rc_dl_begin(&dl, &bad);
    TEST_ASSERT_TRUE(rc_dl_feed(&dl, d, sizeof d));
    TEST_ASSERT_FALSE(rc_dl_end(&dl, why, sizeof why));

    /* the server's length, before anything is written */
    rc_dl_begin(&dl, &f);
    TEST_ASSERT_TRUE_MESSAGE(rc_dl_length(&dl, -1, why, sizeof why), "unknown length (chunked): checked at the end");
    TEST_ASSERT_TRUE(rc_dl_length(&dl, (long)sizeof d, why, sizeof why));
    TEST_ASSERT_FALSE(rc_dl_length(&dl, (long)sizeof d + 1, why, sizeof why));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(why, "5001"), why);
    TEST_ASSERT_FALSE(rc_dl_length(&dl, 0, why, sizeof why));
}

static void test_what_may_be_installed(void)
{
    rc_manifest_t m;
    char why[120];
    TEST_ASSERT_TRUE(parse(GOOD, &m, why));                   /* 0.2.2, both files */
    rc_now_t s = { .have = true, .meter_ours = true, .way_back = true,
                   .link_ver = "link-0.2.2", .meter_idn = "OWON,XDM1241,1,OpenOWON-0.2.1" };
    TEST_ASSERT_TRUE_MESSAGE(rc_may_install(&m, RC_METER, &s, why, sizeof why), why);
    TEST_ASSERT_FALSE_MESSAGE(rc_may_install(&m, RC_LINK, &s, why, sizeof why), "the Link is up to date");

    s.meter_ours = false;
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(why, "OpenOWON"), why);
    s.meter_ours = true;

    s.meter_idn = "OWON,XDM1241,2307121,V4.9.1";              /* stock: never from here */
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    s.meter_idn = "OWON,XDM1241,1,OpenOWON-0.2.2";            /* already this version */
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    s.meter_idn = "OWON,XDM1241,1,OpenOWON-0.2.1";

    s.way_back = false;                                       /* OpenOWON over OpenOWON: no way back needed (#75) */
    TEST_ASSERT_TRUE_MESSAGE(rc_may_install(&m, RC_METER, &s, why, sizeof why), why);
    s.meter_ours = false;                                     /* and never from stock, kept or not */
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    s.meter_ours = true;
    s.way_back = true;

    s.busy = true;
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    s.busy = false;

    s.link_ver = "link-0.2.1";                                /* both newer: the Link first */
    TEST_ASSERT_TRUE_MESSAGE(rc_may_install(&m, RC_LINK, &s, why, sizeof why), why);
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(why, "Link first"), why);
    s.way_back = false; s.meter_ours = false;                 /* the Link needs neither */
    TEST_ASSERT_TRUE(rc_may_install(&m, RC_LINK, &s, why, sizeof why));

    m.file[RC_LINK].ok = false;                               /* a release without the Link's file */
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_LINK, &s, why, sizeof why));
    s.have = false;
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_METER, &s, why, sizeof why));
    TEST_ASSERT_FALSE(rc_may_install(&m, RC_NFILES, &s, why, sizeof why));
}

/* The glue installs the meter only through REQ_INSTALL (link.c, mupd's area
 * 5): release.c never starts the updater itself, names an area or writes
 * to the meter's line. */
static void test_the_glue_has_no_other_way_to_the_meter(void)
{
    FILE *f = fopen("esp32/src/release.c", "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "run from the repository root");
    char line[512];
    int installs = 0;
    while (fgets(line, sizeof line, f)) {
        TEST_ASSERT_NULL_MESSAGE(strstr(line, "mupd_start"), line);
        TEST_ASSERT_NULL_MESSAGE(strstr(line, "AREA"), line);
        TEST_ASSERT_NULL_MESSAGE(strstr(line, "uart_write"), line);
        if (strstr(line, "REQ_INSTALL")) installs++;
    }
    fclose(f);
    TEST_ASSERT_EQUAL_INT(1, installs);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_spec_example_reads);
    RUN_TEST(test_order_and_unknown_keys);
    RUN_TEST(test_wrong_format_is_refused);
    RUN_TEST(test_missing_files);
    RUN_TEST(test_bad_files_are_left_out);
    RUN_TEST(test_notes_only_as_a_web_link);
    RUN_TEST(test_versions_compare);
    RUN_TEST(test_unparsable_versions);
    RUN_TEST(test_meter_version_from_idn);
    RUN_TEST(test_what_is_offered);
    RUN_TEST(test_developer_urls);
    RUN_TEST(test_file_urls);
    RUN_TEST(test_nothing_is_due_unless_asked);
    RUN_TEST(test_check_now);
    RUN_TEST(test_the_glue_checks_only_when_asked);
    RUN_TEST(test_a_download_must_match_size_and_sha);
    RUN_TEST(test_what_may_be_installed);
    RUN_TEST(test_the_glue_has_no_other_way_to_the_meter);
    return UNITY_END();
}
