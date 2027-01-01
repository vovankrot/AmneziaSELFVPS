package main

import (
	"bytes"
	"github.com/xtls/xray-core/core"
	"os"
	"strings"
	"testing"
)

func TestOldSelfVPSProfiles(t *testing.T) {
	replace := strings.NewReplacer(
		"$SERVER_IP_ADDRESS", "203.0.113.8", "$REMOTE_HOST", "203.0.113.8",
		"$XRAY_SERVER_PORT", "443", "$SSXRAY_SERVER_PORT", "443",
		"$XRAY_CLIENT_ID", "11111111-2222-4333-8444-555555555555",
		"$SSXRAY_PASSWORD", "test-only", "$SSXRAY_CIPHER", "aes-256-gcm",
		"$XRAY_KCP_MTU", "1350", "$XRAY_KCP_TTI", "20", "$XRAY_KCP_UPLINK", "10",
		"$XRAY_KCP_DOWNLINK", "20", "$XRAY_KCP_READ_BUFFER", "2", "$XRAY_KCP_WRITE_BUFFER", "2",
		"$XRAY_KCP_CONGESTION", "false", "$XRAY_SITE_NAME", "example.com",
		"$XRAY_PUBLIC_KEY", "AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA",
		"$XRAY_SHORT_ID", "11223344", "$XRAY_XHTTP_PATH", "/test",
		"$XRAY_FINALMASK_BLOCK", `,"finalmask":{"udp":[{"type":"salamander","settings":{"password":"test-only","packetSize":"100-200"}}]}`)
	for _, name := range []string{"xray", "xray_reality", "ssxray"} {
		t.Run(name, func(t *testing.T) {
			raw, err := os.ReadFile("../../client/server_scripts/" + name + "/template.json")
			if err != nil {
				t.Fatal(err)
			}
			cfg := normalizeLegacySalamander(replace.Replace(string(raw)))
			if name == "ssxray" {
				cfg = strings.ReplaceAll(cfg, "geoip:private", "10.0.0.0/8")
			}
			built, err := core.LoadConfig("json", bytes.NewBufferString(cfg))
			if err != nil {
				t.Fatal(err)
			}
			if len(built.Outbound) != 2 || built.Outbound[0].Tag != "proxy" {
				t.Fatal("missing proxy")
			}
		})
	}
}

func TestAmbiguousPeersRejected(t *testing.T) {
	cfg := `{"outbounds":[{"protocol":"socks","settings":{"servers":[{"address":"localhost","port":1},{"address":"localhost","port":2}]}}]}`
	if _, err := core.LoadConfig("json", bytes.NewBufferString(cfg)); err == nil {
		t.Fatal("discarded second endpoint")
	}
}
