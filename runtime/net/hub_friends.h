// Local Duo friend codes. These identify a preference, never an authenticated account.
// Same printable alphabet as GU. Server presence needs a separate opt-in.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define HUB_ALPHABET "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
#define HUB_CODE_LEN 16
#define HUB_RECENT 32
#define HUB_CARD_LEN 24
#define HUB_CARD_MAGIC 0xEA

typedef struct {
    char code[17], name[33];
    bool present;
} HubFriend;

static inline bool hub_normalize(const char *text, char out[17]) {
    int n = 0;
    for (; *text; ++text) {
        char c = *text;
        if (c == ' ' || c == '-') continue;
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (c == 'O') c = '0';
        if (c == 'I' || c == 'L') c = '1';
        if (n == HUB_CODE_LEN || !strchr(HUB_ALPHABET, c)) return false;
        out[n++] = c;
    }
    out[n] = 0;
    return n == HUB_CODE_LEN;
}

static inline bool hub_card_ok(const uint8_t *data, int size) {
    if (size != HUB_CARD_LEN || data[0] != HUB_CARD_MAGIC || data[1] != 'X' || data[2] != 'F' || data[3] != 1)
        return false;
    for (int i = 8; i < HUB_CARD_LEN; ++i)
        if (!data[i] || !strchr(HUB_ALPHABET, data[i])) return false;
    return true;
}

#ifdef __cplusplus
extern "C" {
#endif
enum { DUO_OFF, DUO_WAIT, DUO_READY, DUO_UNAVAILABLE };
typedef struct {
    char code[17];
    bool online, hosting, invited, sent, selected;
} DuoPeer;
typedef struct {
    int status, count, guests;
    struct { uint32_t ip, token; char name[33]; } guest[8];
    DuoPeer peers[15];
    int pending;
    char requests[15][17];
    bool host, locked;
    uint8_t session[16];
} DuoLobby;
void duo_lobby_status(DuoLobby *out);
void duo_friend_action(const char *code, bool invite);
void duo_remove_guest(const uint8_t session[16], uint32_t ip, uint32_t token);
void duo_lock_hub(const uint8_t session[16], bool lock);
void duo_presence_tick(void);
void hubgear_tick(void);
void hub_new_code(char out[17]);
void hub_friends_tick(void);
int hub_friends_list(HubFriend out[HUB_RECENT]);
#ifdef __cplusplus
}
#endif
