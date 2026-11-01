package xray

import "encoding/json"

// SELFVPS historically emitted packetSize for Salamander, but its old core
// ignored it. New upstream interprets it as Gecko, a different wire format.
// Keep existing profiles on the original Salamander protocol. Other masks,
// credentials, routing, DNS and all other fields retain their values.
func normalizeLegacySalamander(config string) string {
	var root map[string]json.RawMessage
	if json.Unmarshal([]byte(config), &root) != nil {
		return config
	}
	changed := false
	for _, direction := range []string{"inbounds", "outbounds"} {
		var entries []map[string]json.RawMessage
		if json.Unmarshal(root[direction], &entries) != nil {
			continue
		}
		directionChanged := false
		for _, entry := range entries {
			var stream map[string]json.RawMessage
			if json.Unmarshal(entry["streamSettings"], &stream) != nil {
				continue
			}
			var mask map[string]json.RawMessage
			if json.Unmarshal(stream["finalmask"], &mask) != nil {
				continue
			}
			var udp []map[string]json.RawMessage
			if json.Unmarshal(mask["udp"], &udp) != nil {
				continue
			}
			streamChanged := false
			for _, item := range udp {
				var kind string
				json.Unmarshal(item["type"], &kind)
				if kind != "salamander" {
					continue
				}
				var settings map[string]json.RawMessage
				if json.Unmarshal(item["settings"], &settings) != nil {
					continue
				}
				if _, ok := settings["packetSize"]; !ok {
					continue
				}
				delete(settings, "packetSize")
				item["settings"], _ = json.Marshal(settings)
				streamChanged = true
			}
			if streamChanged {
				mask["udp"], _ = json.Marshal(udp)
				stream["finalmask"], _ = json.Marshal(mask)
				entry["streamSettings"], _ = json.Marshal(stream)
				directionChanged = true
			}
		}
		if directionChanged {
			root[direction], _ = json.Marshal(entries)
			changed = true
		}
	}
	if !changed {
		return config
	}
	result, err := json.Marshal(root)
	if err != nil {
		return config
	}
	return string(result)
}
