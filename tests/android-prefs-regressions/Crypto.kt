package androidx.security.crypto

import android.app.Application
import android.content.MemoryPreferences

object CryptoProbe {
    val creations = java.util.concurrent.atomic.AtomicInteger()
    var fail = false
}
class MasterKey(app: Application)
fun EncryptedSharedPreferences(app: Application, name: String, key: MasterKey): MemoryPreferences {
    CryptoProbe.creations.incrementAndGet()
    Thread.sleep(5) // Force racing readers through the expensive initialization path.
    if (CryptoProbe.fail) error("Test keystore unavailable")
    return MemoryPreferences()
}
