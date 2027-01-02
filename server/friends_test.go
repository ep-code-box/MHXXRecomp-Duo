package main

import (
	"bytes"
	"encoding/binary"
	"testing"
	"time"
)

func card(me, other byte) []byte {
	b := make([]byte, 66)
	b[0] = 1
	b[1] = 1
	copy(b[2:], bytes.Repeat([]byte{me}, 16))
	copy(b[50:], bytes.Repeat([]byte{other}, 16))
	return b
}
func TestPresenceAndFind(t *testing.T) {
	s := start(t, nil)
	h := dial(t, s)
	info := testInfo(1)
	info[16] = 9
	send(t, h, tHost, header(2, 4), info)
	id := binary.LittleEndian.Uint64(expect(t, h, tHosted))
	poll := func(who, room byte, req []byte, flags byte) {
		c := dial(t, s)
		send(t, c, tPresence, headerAs(2, room, who), req)
		r := expect(t, c, tFriends)
		if len(r) != 11 || r[0] != 1 || r[1] != 1 || r[2] != flags {
			t.Fatalf("flags %d: %x", flags, r)
		}
		if flags == 7 && binary.LittleEndian.Uint64(r[3:]) != id {
			t.Fatal("wrong invitation")
		}
	}
	a, b := card('A', 'B'), card('B', 'A')
	a[18] = 9
	copy(a[34:], a[50:])
	poll(2, 4, b, 0)
	poll(1, 4, a, 1)
	poll(2, 5, b, 0)
	poll(2, 4, b, 7)
	for _, room := range []byte{4, 5} {
		c := dial(t, s)
		send(t, c, tFind, header(2, room), u64(id))
		r := expect(t, c, tHubs)
		if room == 4 && !bytes.Equal(r, append(append(u32(1), u64(id)...), info...)) || room == 5 && !bytes.Equal(r, u32(0)) {
			t.Fatal("wrong hub scope")
		}
	}
	a[18] = 8
	poll(1, 4, a, 1)
	poll(2, 4, b, 1)
}
func TestPresenceBoundaries(t *testing.T) {
	s := new(Server)
	now := time.Now()
	var room [16]byte
	a, b := card('A', 'B'), card('B', 'A')
	for _, bad := range [][]byte{nil, a[:49], a[:65], card('A', 'A'), card('U', 'A'), append(card('A', 'B'), 0)} {
		if _, e := s.presence(1, room, "a", bad, now); e != errBadReq {
			t.Fatal("malformed card accepted")
		}
	}
	s.presence(1, room, "a", a, now)
	if _, e := s.presence(1, room, "c", a, now); e != errBusy {
		t.Fatal("code collision")
	}
	for _, v := range []struct {
		proto uint16
		age   time.Duration
		flags byte
	}{{2, 0, 0}, {1, 0, 1}, {1, friendTTL, 0}} {
		r, e := s.presence(v.proto, room, "b", b, now.Add(v.age))
		if e != 0 || r[2] != v.flags {
			t.Fatal("privacy or expiry")
		}
	}
}

func TestFriendRequestConsent(t *testing.T) {
	s := new(Server)
	now := time.Now()
	room := [16]byte{}
	a, b := card('A', 'B'), card('B', 'A')
	empty := append([]byte{}, b[:50]...)
	empty[1] = 0
	empty[0] = 2
	poll := func(id string, card []byte) []byte {
		r, e := s.presence(2, room, id, card, now)
		if e != 0 {
			t.Fatal(e)
		}
		return r
	}
	poll("a", a)
	if len(poll("b", empty)) != 3 {
		t.Fatal("legacy identity leaked")
	}
	a[0] = 2
	poll("a", a)
	if r := poll("b", empty); len(r) != 19 || r[2] != 1 || !bytes.Equal(r[3:], a[2:18]) {
		t.Fatal("no request")
	}
	b[0] = 2
	if r := poll("b", b); len(r) != 12 || r[2] != 1 || r[11] != 0 {
		t.Fatal("mutual contact still pending")
	}
	now = now.Add(friendTTL)
	if len(poll("b", empty)) != 3 {
		t.Fatal("expired request")
	}
}
