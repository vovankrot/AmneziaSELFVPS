package socks5

import (
	"net"
	"testing"
	"time"

	apicommon "github.com/enfein/mieru/v3/apis/common"
)

func TestSelfVPSRelayExit(t *testing.T) {
	for _, first := range []string{"udp", "stream"} {
		t.Run(first, func(t *testing.T) {
			socket, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer socket.Close()
			server, client := net.Pipe()
			defer client.Close()
			defer server.Close()
			done := make(chan error, 1)
			go func() {
				done <- RunUDPAssociateLoop(socket, apicommon.NewPacketOverStreamTunnel(server), nil)
			}()
			if first == "udp" {
				socket.Close()
			} else {
				client.Close()
			}
			select {
			case err := <-done:
				if err == nil {
					t.Fatal("missing relay exit error")
				}
			case <-time.After(time.Second):
				t.Fatal("relay still blocked on opposite endpoint")
			}
		})
	}
}
