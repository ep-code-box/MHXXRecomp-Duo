// Optional MHXX protocol-2 extension. Included by ldn.c after the socket helpers.
// No network or DNS on the game/UI threads. Never use codes for authorization.
static struct {
    FriendSettings settings;
    DuoLobby view;
    uint64_t ids[15], next, expires, invite_end, search_end, wanted;
    char invite[17];
    uint8_t session[16];
    bool running;
} duo;
static pthread_mutex_t duo_mu = PTHREAD_MUTEX_INITIALIZER;

// Recheck both session and per-connection token. The reader owns cleanup
// and updates NetworkInfo, so the render thread never joins the writer.
void duo_remove_guest(const uint8_t session[16], uint32_t ip, uint32_t token) {
    pthread_mutex_lock(&L.mu);
    if (L.state == ST_AP_CREATED && !memcmp(session, L.info + NI_SESSION_ID, 16)) {
        for (int i = 1; i < MAX_NODES; ++i) {
            Link *l = &L.nodes[i];
            if (!l->alive || l->removed || l->ip != ip || l->token != token) continue;
            uint32_t reason = DR_REJECTED;
            l->removed = true;
            link_send(l, F_DESTROY, &reason, sizeof reason, NULL, 0);
            shutdown(l->s, 0);  // stop receiving, flush the rejection before closing
            break;
        }
    }
    pthread_mutex_unlock(&L.mu);
}

void duo_lock_hub(const uint8_t session[16], bool lock) {
    pthread_mutex_lock(&L.mu);
    if (L.state == ST_AP_CREATED && !memcmp(session, L.info + NI_SESSION_ID, 16)) {
        L.duo_locked = lock;
        L.info[NI_ACCEPT_POLICY] = lock ? 1 : (uint8_t)L.accept_policy;
        push_info_locked(0);
    }
    pthread_mutex_unlock(&L.mu);
}

static bool duo_same(const FriendSettings *settings) {
    FriendSettings now;
    return config_live_presence(&now) && !memcmp(&now, settings, sizeof now);
}

void duo_lobby_status(DuoLobby *out) {
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&duo_mu);
    if (duo_same(&duo.settings) && now < duo.expires) {
        *out = duo.view;
        for (int i = 0; i < out->count; ++i) {
            DuoPeer *p = &out->peers[i];
            p->sent = now < duo.invite_end && !strcmp(p->code, duo.invite);
            p->selected = now < duo.search_end && duo.wanted && duo.wanted == duo.ids[i];
        }
    } else memset(out, 0, sizeof *out);
    pthread_mutex_unlock(&duo_mu);
    pthread_mutex_lock(&L.mu);
    out->host = !ldn_crossplay() && L.state == ST_AP_CREATED;
    out->locked = out->host && L.duo_locked;
    if (out->host) {
        memcpy(out->session, L.info + NI_SESSION_ID, 16);
        for (int i = 1; i < MAX_NODES && out->guests < 8; ++i) {
            Link *l = &L.nodes[i];
            if (!l->alive || l->removed) continue;
            int j = out->guests++;
            out->guest[j].ip = l->ip;
            out->guest[j].token = l->token;
            memcpy(out->guest[j].name, node_at(L.info, i) + NODE_NAME, 32);
            for (int k = 0; k < 32 && out->guest[j].name[k]; ++k)
                if ((unsigned char)out->guest[j].name[k] < 32) out->guest[j].name[k] = ' ';
        }
    }
    pthread_mutex_unlock(&L.mu);
}

void duo_friend_action(const char *code, bool invite) {
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&duo_mu);
    if (duo_same(&duo.settings) && now < duo.expires) {
        for (int i = 0; i < duo.view.count; ++i) {
            DuoPeer *p = &duo.view.peers[i];
            if (!p->online || strcmp(code, p->code)) continue;
            if (invite) {
                bool cancel = now < duo.invite_end && !strcmp(code, duo.invite);
                memcpy(duo.invite, p->code, 17);
                duo.invite_end = cancel ? 0 : now + 90000000000ull;
                duo.next = 0;
            } else if (p->hosting) {
                bool cancel = now < duo.search_end && duo.wanted == duo.ids[i];
                duo.wanted = cancel ? 0 : duo.ids[i];
                duo.search_end = now + 60000000000ull;
            }
        }
    }
    pthread_mutex_unlock(&duo_mu);
}

static uint64_t duo_search(void) {
    uint64_t now = plat_now_ns(), id = 0;
    pthread_mutex_lock(&duo_mu);
    if (now < duo.search_end && now < duo.expires && duo_same(&duo.settings)) id = duo.wanted;
    pthread_mutex_unlock(&duo_mu);
    return id;
}

typedef struct {
    FriendSettings settings;
    uint8_t session[16];
    char invite[17];
} DuoQuery;

static int duo_query(DuoQuery *q, DuoLobby *out, uint64_t *ids) {
    char srv[LOBBY_NAME];
    if (!lobby_server_of(q->settings.server, srv)) return DUO_OFF;
    uint8_t req[LOBBY_HEADER + 50 + 15 * 16] = {0}, type;
    uint8_t *b = req + LOBBY_HEADER;
    b[0] = q->settings.requests ? 2 : 1;
    memcpy(b + 2, q->settings.code, 16);
    memcpy(b + 18, q->session, 16);
    const char *list = q->settings.list;
    while (*list && b[1] < 15) {
        size_t n = strcspn(list, " ");
        char code[17] = {0}, raw[17] = {0};
        if (n == 16) memcpy(raw, list, 16);
        list += n;
        while (*list == ' ') ++list;
        if (!hub_normalize(raw, code) || !strcmp(code, q->settings.code)) continue;
        bool duplicate = false;
        for (int i = 0; i < b[1]; ++i) duplicate |= !strcmp(out->peers[i].code, code);
        if (duplicate) continue;
        if (!strcmp(code, q->invite)) memcpy(b + 34, code, 16);
        memcpy(out->peers[b[1]].code, code, 17);
        memcpy(b + 50 + b[1]++ * 16, code, 16);
    }
    if (!b[1] && !q->settings.requests) return DUO_OFF;
    hnet_init();
    struct sockaddr_in addr;
    if (!resolve_host(srv, LOBBY_PORT, &addr) || !duo_same(&q->settings)) return DUO_UNAVAILABLE;
    hsock sock = connect_to(&addr, 2000);
    if (sock == BADSOCK) return DUO_UNAVAILABLE;
    hset_timeout(sock, 2500);
    static __thread uint8_t buf[MAX_FRAME];
    int n = -1;
    lobby_header(req, q->settings.key);
    if (duo_same(&q->settings) && frame_send(sock, S_PRESENCE, req, LOBBY_HEADER + 50 + 16*b[1], NULL, 0))
        n = frame_recv(sock, &type, buf);
    hclose(sock);
    int base = 2 + 9*b[1];
    if (n < base || type != S_FRIENDS || buf[0] != b[0] || buf[1] != b[1]) return DUO_UNAVAILABLE;
    if (b[0] == 2) {
        if (n <= base || buf[base] > 15 || n != base + 1 + 16*buf[base]) return DUO_UNAVAILABLE;
        for (int i = 0; i < buf[base]; ++i) {
            char code[17] = {0}, normalized[17];
            memcpy(code, buf + base + 1 + 16*i, 16);
            if (!hub_normalize(code, normalized) || strcmp(normalized, code) ||
                !strcmp(code, q->settings.code) || (i && strcmp(code, out->requests[i-1]) <= 0))
                return DUO_UNAVAILABLE;
            memcpy(out->requests[i], code, 17);
        }

    } else if (n != base) return DUO_UNAVAILABLE;
    for (int i = 0; i < b[1]; ++i) {
        const uint8_t *e = buf + 2 + 9*i;
        ids[i] = rd64(e + 1);
        if ((e[0] != 0 && e[0] != 1 && e[0] != 3 && e[0] != 7) || (!!ids[i] != !!(e[0]&2)))
            return DUO_UNAVAILABLE;
        out->peers[i].online = e[0]&1;
        out->peers[i].hosting = e[0]&2;
        out->peers[i].invited = e[0]&4;
    }
    if (b[0] == 2) out->pending = buf[base];
    out->count = b[1];
    return DUO_READY;
}

static void *duo_worker(void *arg) {
    DuoQuery *q = arg;
    DuoLobby result = {0};
    uint64_t ids[15] = {0};
    result.status = duo_query(q, &result, ids);
    pthread_mutex_lock(&duo_mu);
    if (duo_same(&q->settings) && !memcmp(duo.session, q->session, 16)) {
        for (int i = 0; i < result.count; ++i) {
            if (result.peers[i].invited && (!duo.view.peers[i].invited || ids[i] != duo.ids[i])) {
                overlay_notice(settings_text(config_language(), "Invited you"), result.peers[i].code);
                break;
            }
        }
        duo.view = result;
        memcpy(duo.ids, ids, sizeof ids);
        duo.expires = plat_now_ns() + 35000000000ull;
        bool found = false;
        for (int i = 0; i < result.count; ++i) found |= ids[i] == duo.wanted;
        if (!found) duo.wanted = 0;
        if (result.status == DUO_UNAVAILABLE) duo.next = plat_now_ns() + 60000000000ull;
    }
    duo.running = false;
    pthread_mutex_unlock(&duo_mu);
    free(q);
    return NULL;
}

void duo_presence_tick(void) {
    static uint64_t check;
    uint64_t now = plat_now_ns();
    if (now < check) return;
    check = now + 1000000000ull;
    FriendSettings cfg;
    bool enabled = config_live_presence(&cfg) && (*cfg.list || cfg.requests);
    uint8_t session[16] = {0};
    if (enabled) {
        pthread_mutex_lock(&L.mu);
        if (!ldn_crossplay() && L.state == ST_AP_CREATED && !L.duo_locked) memcpy(session, L.info + NI_SESSION_ID, 16);
        pthread_mutex_unlock(&L.mu);
    }
    pthread_mutex_lock(&duo_mu);
    if (!enabled || memcmp(&cfg, &duo.settings, sizeof cfg) || memcmp(session, duo.session, 16)) {
        duo.settings = cfg;
        memcpy(duo.session, session, 16);
        duo.invite_end = duo.wanted = duo.next = duo.expires = 0;
        duo.view = (DuoLobby){0};
    }
    if (enabled && !duo.running && now >= duo.next) {
        duo.next = now + 12000000000ull;
        DuoQuery *q = calloc(1, sizeof *q);
        if (q) {
            q->settings = cfg;
            memcpy(q->session, session, 16);
            if (now < duo.invite_end) memcpy(q->invite, duo.invite, 17);
            pthread_t th;
            if (pthread_create(&th, NULL, duo_worker, q)) free(q);
            else { duo.running = true; pthread_detach(th); }
        }
    }
    pthread_mutex_unlock(&duo_mu);
}
