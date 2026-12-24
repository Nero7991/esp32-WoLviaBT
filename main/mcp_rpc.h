#pragma once

// Model Context Protocol server, JSON-RPC part only: no HTTP and no hardware, so it is tested on
// the host (main/test_host). Stateless Streamable HTTP: one request in, one JSON answer out.

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    // Status as JSON text, malloc'd (freed by the caller), NULL on failure.
    char *(*status)(void);
    // action: "on", "off" or "reset". Writes a message for the user; false means it was refused.
    bool (*action)(const char *action, bool force, char *msg, size_t len);
    const char *version;
} mcp_ops_t;

// Returns the malloc'd response body, or NULL when there is none (a notification, or out of
// memory). http_status is 200, 202, 400 or 500.
char *mcp_rpc_handle(const char *body, const mcp_ops_t *ops, int *http_status);
