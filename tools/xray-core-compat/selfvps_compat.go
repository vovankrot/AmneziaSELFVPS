package conf

import (
    "github.com/xtls/xray-core/transport/internet"
    "github.com/xtls/xray-core/transport/internet/finalmask/salamander"
)

// Preserve SELFVPS profiles created before the upstream public-address guard.
// Salamander is obfuscation, not TLS or authenticated encryption. This exception
// deliberately applies only to VLESS/mKCP with one plain Salamander UDP mask.
func selfvpsLegacySalamander(stream *internet.StreamConfig) bool {
    if stream == nil || stream.ProtocolName != "mkcp" || len(stream.Udpmasks) != 1 || len(stream.Tcpmasks) != 0 || stream.Udpmasks[0] == nil {
        return false
    }
    mask, err := stream.Udpmasks[0].GetInstance()
    if err != nil { return false }
    config, ok := mask.(*salamander.Config)
    return ok && len(config.Password) >= 4
}
