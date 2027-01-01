package dev.kritika.engine
internal object NativeBridge {
    init { System.loadLibrary("kritika_core") }
    external fun nativeInit(): Boolean
    external fun nativeResize(width: Int, height: Int)
    external fun nativeFrame()
    external fun nativeTouch(timeNs: Long, pointer: Int, index: Int, phase: Int, x: Float, y: Float)
    external fun nativePause()
    external fun nativeResume()
    external fun nativeRelease()
}
