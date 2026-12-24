#include "mcp_rpc.h"

#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

#define DEFAULT_PROTOCOL "2025-06-18"
static const char *const s_protocols[] = { "2025-03-26", "2025-06-18", "2025-11-25" };

static const char TOOLS[] =
    "{\"tools\":["
    "{\"name\":\"status\",\"description\":\"State of the wake board and the BC-250: psu.on (ATX "
    "supply switched on), bt.host_up (BC-250 answering on the Ethernet cable), eth_link, uptime of "
    "the board. psu is null when supply control is off. bt.host_up is only reliable while "
    "eth_power is on.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{}},"
    "\"annotations\":{\"readOnlyHint\":true}},"
    "{\"name\":\"power_on\",\"description\":\"Turn the BC-250 on: switches the ATX supply on if the "
    "board controls it, then sends Wake-on-LAN. Returns at once; the BC-250 takes about 35 s to "
    "boot, so poll status until bt.host_up is true.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{}},"
    "\"annotations\":{\"readOnlyHint\":false,\"destructiveHint\":false,\"idempotentHint\":true}},"
    "{\"name\":\"power_off\",\"description\":\"Cut the ATX supply. This is not a clean shutdown: shut "
    "the BC-250 down first. Refused unless it has been silent for 60 s. force cuts the power of a "
    "running machine and loses unsaved data: use it only when the user asked for that.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"force\":{\"type\":\"boolean\","
    "\"description\":\"Cut the power even if the BC-250 is running\"}}},"
    "\"annotations\":{\"readOnlyHint\":false,\"destructiveHint\":true,\"idempotentHint\":true}},"
    "{\"name\":\"hard_reset\",\"description\":\"Cut the BC-250's power at once without any check, wait "
    "5 s and turn it back on. For a hung machine. Unsaved data is lost: use it only when the user "
    "asked for a hard reset.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{}},"
    "\"annotations\":{\"readOnlyHint\":false,\"destructiveHint\":true,\"idempotentHint\":false}}"
    "]}";

static cJSON *initialize(const cJSON *params, const mcp_ops_t *ops)
{
    const char *want = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "protocolVersion"));
    const char *use = DEFAULT_PROTOCOL;
    for (size_t i = 0; want && i < sizeof(s_protocols) / sizeof(s_protocols[0]); i++) {
        if (strcmp(want, s_protocols[i]) == 0) {
            use = s_protocols[i];
        }
    }
    cJSON *r = cJSON_CreateObject();
    cJSON_AddStringToObject(r, "protocolVersion", use);
    cJSON_AddObjectToObject(cJSON_AddObjectToObject(r, "capabilities"), "tools");
    cJSON *si = cJSON_AddObjectToObject(r, "serverInfo");
    cJSON_AddStringToObject(si, "name", "wol-via-bt");
    cJSON_AddStringToObject(si, "version", ops->version ? ops->version : "unknown");
    return r;
}

static cJSON *text_result(const char *text, bool is_error)
{
    cJSON *r = cJSON_CreateObject();
    cJSON *c = cJSON_CreateObject();
    cJSON_AddStringToObject(c, "type", "text");
    cJSON_AddStringToObject(c, "text", text);
    cJSON_AddItemToArray(cJSON_AddArrayToObject(r, "content"), c);
    cJSON_AddBoolToObject(r, "isError", is_error);
    return r;
}

// NULL with *err set for an unknown tool or bad arguments.
static cJSON *tools_call(const cJSON *params, const mcp_ops_t *ops, const char **err)
{
    const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "name"));
    const cJSON *args = cJSON_GetObjectItemCaseSensitive(params, "arguments");
    const char *action = NULL;
    bool force = false;
    if (!name) {
        *err = "missing tool name";
        return NULL;
    }
    if (strcmp(name, "status") == 0) {
        char *s = ops->status();
        cJSON *r = text_result(s ? s : "out of memory", s == NULL);
        free(s);
        return r;
    }
    if (strcmp(name, "power_on") == 0) {
        action = "on";
    } else if (strcmp(name, "hard_reset") == 0) {
        action = "reset";
    } else if (strcmp(name, "power_off") == 0) {
        action = "off";
        const cJSON *f = cJSON_GetObjectItemCaseSensitive(args, "force");
        if (f && !cJSON_IsBool(f)) { // never guess at a request to cut power
            *err = "force must be true or false";
            return NULL;
        }
        force = cJSON_IsTrue(f);
    } else {
        *err = "unknown tool";
        return NULL;
    }
    char msg[128] = "";
    bool ok = ops->action(action, force, msg, sizeof(msg));
    return text_result(msg, !ok);
}

static char *finish(cJSON *root)
{
    char *out = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return out;
}

static char *error_reply(const cJSON *id, int code, const char *message)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "jsonrpc", "2.0");
    cJSON_AddItemToObject(root, "id", id ? cJSON_Duplicate(id, true) : cJSON_CreateNull());
    cJSON *e = cJSON_AddObjectToObject(root, "error");
    cJSON_AddNumberToObject(e, "code", code);
    cJSON_AddStringToObject(e, "message", message);
    return finish(root);
}

char *mcp_rpc_handle(const char *body, const mcp_ops_t *ops, int *http_status)
{
    *http_status = 200;
    cJSON *req = cJSON_Parse(body);
    if (!req) {
        *http_status = 400;
        return error_reply(NULL, -32700, "parse error");
    }
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(req, "id");
    const char *method = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(req, "method"));
    const cJSON *params = cJSON_GetObjectItemCaseSensitive(req, "params");
    char *out = NULL;
    if (!cJSON_IsObject(req) || !method ||
        (id && !cJSON_IsString(id) && !cJSON_IsNumber(id))) {
        *http_status = 400;
        out = error_reply(NULL, -32600, "invalid request");
    } else if (!id) {
        *http_status = 202; // notification: accepted, nothing to answer, never acted on
    } else {
        const char *err = NULL;
        cJSON *result = NULL;
        int code = -32602;
        if (strcmp(method, "initialize") == 0) {
            result = initialize(params, ops);
        } else if (strcmp(method, "ping") == 0) {
            result = cJSON_CreateObject();
        } else if (strcmp(method, "tools/list") == 0) {
            result = cJSON_Parse(TOOLS);
        } else if (strcmp(method, "tools/call") == 0) {
            result = tools_call(params, ops, &err);
        } else {
            code = -32601;
            err = "method not found";
        }
        if (result) {
            cJSON *root = cJSON_CreateObject();
            cJSON_AddStringToObject(root, "jsonrpc", "2.0");
            cJSON_AddItemToObject(root, "id", cJSON_Duplicate(id, true));
            cJSON_AddItemToObject(root, "result", result);
            out = finish(root);
        } else {
            out = err ? error_reply(id, code, err) : NULL;
        }
        if (!out) {
            *http_status = 500;
        }
    }
    cJSON_Delete(req);
    return out;
}
