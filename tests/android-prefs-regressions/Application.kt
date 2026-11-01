package android.app

import android.content.Context
import android.content.MemoryPreferences

class Application : Context() {
    val fallback = MemoryPreferences()
    fun getSharedPreferences(name: String, mode: Int) = fallback
}
