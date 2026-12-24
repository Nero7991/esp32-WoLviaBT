#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "mcp_rpc.h"

static int s_fail, s_calls;
static char s_action[8];
static bool s_force, s_ok;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); s_fail++; } } while (0)

static char *op_status(void)
{
    char *s = malloc(16);
    strcpy(s, "{\"psu\":null}");
    return s;
}
static bool op_action(const char *a, bool force, char *msg, size_t len)
{
    s_calls++;
    snprintf(s_action, sizeof(s_action), "%s", a);
    s_force = force;
    snprintf(msg, len, "said \"%s\"", a);
    return s_ok;
}
static const mcp_ops_t OPS = { op_status, op_action, "v1" };

// Sends body, expects this HTTP status and (if not NULL) this text in the answer.
static void expect(const char *body, int status, const char *want)
{
    int st = 0;
    char *r = mcp_rpc_handle(body, &OPS, &st);
    if (st != status || (want ? !r || !strstr(r, want) : r != NULL)) {
        printf("FAIL %s\n  -> %d %s\n", body, st, r ? r : "(none)");
        s_fail++;
    }
    if (r) {
        cJSON *j = cJSON_Parse(r);
        CHECK(j != NULL);
        cJSON_Delete(j);
    }
    free(r);
}
#define CALL(p) "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":" p "}"

int main(void)
{
    expect("{\"jsonrpc\":\"2.0\",\"id\":0,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-11-25\"}}",
           200, "\"protocolVersion\":\"2025-11-25\"");
    expect("{\"jsonrpc\":\"2.0\",\"id\":\"a\",\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"1999-01-01\"}}",
           200, "\"id\":\"a\",\"result\":{\"protocolVersion\":\"2025-06-18\"");
    expect("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\"}", 200, "\"tools\":{}");
    expect("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}", 202, NULL);
    expect("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"ping\"}", 200, "\"result\":{}");
    expect("{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/list\"}", 200, "\"name\":\"hard_reset\"");
    expect("{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"nope\"}", 200, "-32601");
    expect("{oops", 400, "-32700");
    expect("[]", 400, "-32600");
    expect("{\"jsonrpc\":\"2.0\",\"id\":3}", 400, "-32600");

    // Nothing here may reach the hardware.
    expect("{\"jsonrpc\":\"2.0\",\"method\":\"tools/call\",\"params\":{\"name\":\"hard_reset\"}}", 202, NULL);
    expect(CALL("{\"name\":\"nope\"}"), 200, "-32602");
    expect(CALL("{}"), 200, "-32602");
    expect(CALL("{\"name\":\"power_off\",\"arguments\":{\"force\":\"yes\"}}"), 200, "-32602");
    expect(CALL("{\"name\":\"status\"}"), 200, "{\\\"psu\\\":null}");
    CHECK(s_calls == 0);

    s_ok = true;
    expect(CALL("{\"name\":\"power_on\",\"arguments\":{}}"), 200, "\"isError\":false");
    CHECK(s_calls == 1 && strcmp(s_action, "on") == 0 && !s_force);
    expect(CALL("{\"name\":\"hard_reset\"}"), 200, "said \\\"reset\\\"");
    CHECK(s_calls == 2 && strcmp(s_action, "reset") == 0);
    s_ok = false;
    expect(CALL("{\"name\":\"power_off\"}"), 200, "\"isError\":true");
    CHECK(s_calls == 3 && strcmp(s_action, "off") == 0 && !s_force);
    expect(CALL("{\"name\":\"power_off\",\"arguments\":{\"force\":true}}"), 200, "\"isError\":true");
    CHECK(s_calls == 4 && s_force);

    printf("mcp_rpc: %d failed\n", s_fail);
    return s_fail != 0;
}
