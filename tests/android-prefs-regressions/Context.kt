package android.content

open class Context {
    companion object { const val MODE_PRIVATE = 0 }
}

interface SharedPreferences {
    fun edit(): Editor
    fun getBoolean(key: String, fallback: Boolean): Boolean
    fun getString(key: String, fallback: String?): String?
    fun getInt(key: String, fallback: Int): Int
    fun getLong(key: String, fallback: Long): Long
    fun getFloat(key: String, fallback: Float): Float

    interface Editor {
        fun putBoolean(key: String, value: Boolean): Editor
        fun putString(key: String, value: String?): Editor
        fun putInt(key: String, value: Int): Editor
        fun putLong(key: String, value: Long): Editor
        fun putFloat(key: String, value: Float): Editor
        fun apply()
    }
}

class MemoryPreferences : SharedPreferences, SharedPreferences.Editor {
    private val values = java.util.concurrent.ConcurrentHashMap<String, Any>()
    override fun edit() = this
    override fun getBoolean(key: String, fallback: Boolean) = values[key] as? Boolean ?: fallback
    override fun getString(key: String, fallback: String?) = values[key] as? String ?: fallback
    override fun getInt(key: String, fallback: Int) = values[key] as? Int ?: fallback
    override fun getLong(key: String, fallback: Long) = values[key] as? Long ?: fallback
    override fun getFloat(key: String, fallback: Float) = values[key] as? Float ?: fallback
    override fun putBoolean(key: String, value: Boolean) = apply { values[key] = value }
    override fun putString(key: String, value: String?) = apply {
        if (value == null) values.remove(key) else values[key] = value
    }
    override fun putInt(key: String, value: Int) = apply { values[key] = value }
    override fun putLong(key: String, value: Long) = apply { values[key] = value }
    override fun putFloat(key: String, value: Float) = apply { values[key] = value }
    override fun apply() {}
}
