package main

import (
	"bytes"
	"sort"
	"strings"
	"time"
)

// Optional Duo extension to MHXX lobby protocol 2. Codes are self-reported
// labels. They never confer admission, friend privileges or passcode exemptions.
const (
	tPresence = 7
	tFind     = 8
	tFriends  = 21
	friendTTL = 35 * time.Second
	maxVisits = 4096
)

type friendKey struct {
	proto uint16
	room  [16]byte
	code  string
}
type friendVisit struct {
	requests bool
	pid      string
	until    time.Time
	list     map[string]bool
	invite   string
	hub      uint64
}

func validCode(code string) bool {
	if len(code) != 16 {
		return false
	}
	for i := range code {
		if strings.IndexByte("0123456789ABCDEFGHJKMNPQRSTVWXYZ", code[i]) < 0 {
			return false
		}
	}
	return true
}

// v1, count, code[16], hosted session[16], invitation target[16], saved codes.
// Answer in request order: v1, count, repeated (flags, little-endian hub id).
func (s *Server) presence(proto uint16, room [16]byte, pid string, b []byte, now time.Time) ([]byte, uint32) {
	if len(b) < 50 || (b[0] != 1 && b[0] != 2) || b[1] > 15 || len(b) != 50+16*int(b[1]) {
		return nil, errBadReq
	}
	me := friendKey{proto, room, string(b[2:18])}
	if !validCode(me.code) {
		return nil, errBadReq
	}
	v := friendVisit{requests: b[0] == 2, pid: pid, until: now.Add(friendTTL), list: make(map[string]bool)}
	for i := 50; i < len(b); i += 16 {
		code := string(b[i : i+16])
		if !validCode(code) || code == me.code || v.list[code] {
			return nil, errBadReq
		}
		v.list[code] = true
	}
	var blank [16]byte
	if !bytes.Equal(b[34:50], blank[:]) {
		v.invite = string(b[34:50])
		if !v.list[v.invite] {
			return nil, errBadReq
		}
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	for k, old := range s.friends {
		if !now.Before(old.until) {
			delete(s.friends, k)
		}
	}
	if old, ok := s.friends[me]; ok {
		if old.pid != pid {
			return nil, errBusy
		}
	} else if len(s.friends) >= maxVisits {
		return nil, errBusy
	}
	if !bytes.Equal(b[18:34], blank[:]) {
		for id, h := range s.hubs {
			if h.pid == pid && h.proto == proto && h.room == room && bytes.Equal(h.info[16:32], b[18:34]) {
				v.hub = id
				break
			}
		}
	}
	if s.friends == nil {
		s.friends = make(map[friendKey]friendVisit)
	}
	s.friends[me] = v
	out := []byte{b[0], b[1]}
	for i := 50; i < len(b); i += 16 {
		other := s.friends[friendKey{proto, room, string(b[i : i+16])}]
		var flags byte
		var id uint64
		if other.list[me.code] {
			flags = 1
			if h := s.hubs[other.hub]; h != nil && h.pid == other.pid && h.proto == proto && h.room == room {
				id = other.hub
				flags |= 2
				if other.invite == me.code {
					flags |= 4
				}
			}
		}
		out = append(append(out, flags), u64(id)...)
	}
	// v2 peers consent to revealing their code to contacts they added.
	// Never expose the presence or hub of a one-way contact.
	if v.requests {
		var pending []string
		for k, other := range s.friends {
			if k.proto == proto && k.room == room && other.requests && other.list[me.code] && !v.list[k.code] {
				pending = append(pending, k.code)
			}
		}
		sort.Strings(pending)
		if len(pending) > 15 {
			pending = pending[:15]
		}
		out = append(out, byte(len(pending)))
		for _, code := range pending {
			out = append(out, code...)
		}
	}
	return out, 0
}
