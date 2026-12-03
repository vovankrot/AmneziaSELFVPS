"""Narrow Mieru 3.40.0 client-only UDP bind correction; wire format unchanged."""
import hashlib
from pathlib import Path

def apply(source):
    path=source/'pkg/socks5/handler.go'
    data=path.read_text(encoding='utf-8')
    old='udpConn, err = net.ListenUDP("udp4", nil)'
    if data.count(old)!=1: raise ValueError('Unexpected pinned SOCKS client source')
    data=data.replace(old,'udpConn, err = net.ListenUDP("udp4", clientUDPBind(userConn))')
    data+='''
// clientUDPBind keeps the local UDP relay on the accepted TCP interface.
// In SELFVPS the TCP listener is loopback-only. Unspecified/IPv6 addresses
// use IPv4 loopback because this relay uses udp4.
func clientUDPBind(conn net.Conn) *net.UDPAddr {
    ip := net.IPv4(127, 0, 0, 1)
    if addr, ok := conn.LocalAddr().(*net.TCPAddr); ok {
        if v4 := addr.IP.To4(); v4 != nil && !v4.IsUnspecified() { ip = v4 }
    }
    return &net.UDPAddr{IP: ip}
}
'''
    path.write_text(data,encoding='utf-8')
    (source/'pkg/socks5/selfvps_udp_bind_test.go').write_text('''package socks5
import ("net"; "testing")
type udpBindTestConn struct { net.Conn; addr net.Addr }
func (c udpBindTestConn) LocalAddr() net.Addr { return c.addr }
func TestSelfvpsClientUDPBind(t *testing.T) {
 for _, test := range []struct{input,expected string}{
  {"127.0.0.1","127.0.0.1"}, {"192.168.1.2","192.168.1.2"},
  {"0.0.0.0","127.0.0.1"}, {"::1","127.0.0.1"}, {"::","127.0.0.1"},
 } {
  t.Run(test.input,func(t *testing.T) {
   bind:=clientUDPBind(udpBindTestConn{addr:&net.TCPAddr{IP:net.ParseIP(test.input)}})
   if bind.IP.String()!=test.expected {t.Fatalf("bind=%v expected=%s",bind,test.expected)}
  })
 }
 socket,err:=net.ListenUDP("udp4",clientUDPBind(udpBindTestConn{addr:&net.TCPAddr{IP:net.ParseIP("127.0.0.1")}}))
 if err!=nil {t.Fatal(err)}; defer socket.Close()
 if !socket.LocalAddr().(*net.UDPAddr).IP.IsLoopback() {t.Fatal("UDP relay bound outside loopback")}
}
''',encoding='utf-8')

if __name__=='__main__':
    import sys
    apply(Path(sys.argv[1]))
