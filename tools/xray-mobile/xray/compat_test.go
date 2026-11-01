package xray

import (
	"encoding/json"
	"reflect"
	"testing"
)

func TestLegacySalamanderRetainsWireProtocol(t *testing.T) {
	original := `{"dns":{"servers":["localhost"]},"routing":{"rules":[]},"outbounds":[{"streamSettings":{"finalmask":{"udp":[{"type":"salamander","settings":{"password":"test-only","packetSize":"100-200"}},{"type":"other","settings":{"packetSize":"100-200"}}]}}}],"inbounds":[{"streamSettings":{"finalmask":{"udp":[{"type":"salamander","settings":{"password":"test-only","packetSize":"100-200"}}]}}}]}`
	var expected, actual map[string]interface{}
	json.Unmarshal([]byte(original), &expected)
	for _, direction := range []string{"inbounds", "outbounds"} {
		entry := expected[direction].([]interface{})[0].(map[string]interface{})
		stream := entry["streamSettings"].(map[string]interface{})
		mask := stream["finalmask"].(map[string]interface{})
		item := mask["udp"].([]interface{})[0].(map[string]interface{})
		delete(item["settings"].(map[string]interface{}), "packetSize")
	}
	if err := json.Unmarshal([]byte(normalizeLegacySalamander(original)), &actual); err != nil {
		t.Fatal(err)
	}
	if !reflect.DeepEqual(expected, actual) {
		t.Fatal("unrelated profile values changed")
	}
}

func TestUnrelatedAndInvalidProfilesAreUnchanged(t *testing.T) {
	for _, input := range []string{"invalid JSON", "null", `{"outbounds":[{"protocol":"freedom"}]}`, `{"outbounds":[{"streamSettings":{"finalmask":{"udp":[{"type":"salamander","settings":{"password":"test-only"}}]}}}]}`} {
		if normalizeLegacySalamander(input) != input {
			t.Fatalf("changed: %s", input)
		}
	}
}
