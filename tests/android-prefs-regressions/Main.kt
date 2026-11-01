package org.amnezia.vpn.util

import android.app.Application
import androidx.security.crypto.CryptoProbe
import java.util.concurrent.Callable
import java.util.concurrent.Executors

fun main(args: Array<String>) {
    val app = Application()
    CryptoProbe.fail = args.firstOrNull() == "fallback"
    Prefs.init(app)
    val executor = Executors.newFixedThreadPool(24)
    try {
        val readers = executor.invokeAll((0 until 96).map { Callable { Prefs.prefs } })
        val first = readers.first().get()
        check(readers.all { it.get() === first }) { "Racing readers created separate stores" }
        check(CryptoProbe.creations.get() == 1) { "Keystore reopened on every read" }
        check((first === app.fallback) == CryptoProbe.fail)
        Prefs.save("bool", true); check(Prefs.load<Boolean>("bool"))
        Prefs.save("string", "unchanged-format"); check(Prefs.load<String>("string") == "unchanged-format")
        Prefs.save("int", 42); check(Prefs.load<Int>("int") == 42)
        Prefs.save("long", 5000000000L); check(Prefs.load<Long>("long") == 5000000000L)
        Prefs.save("float", 1.5f); check(Prefs.load<Float>("float") == 1.5f)
        repeat(1000) { check(Prefs.load<Int>("int") == 42) }
        check(CryptoProbe.creations.get() == 1)
        println("PASS ${if (CryptoProbe.fail) "fallback" else "encrypted"}: 96 racing readers, one store, all preference types, 1000 reads")
    } finally {
        executor.shutdownNow()
    }
}
