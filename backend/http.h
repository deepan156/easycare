#ifndef HTTP_H
#define HTTP_H

#include <stddef.h>
#include <winsock2.h>

/* Handles one accepted client socket connection and closes it when done. */
void http_handle_client(SOCKET client_sock, const char *frontend_dir);

#endif /* HTTP_H */
