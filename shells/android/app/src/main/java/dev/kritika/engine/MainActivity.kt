package dev.kritika.engine
import android.app.Activity
import android.os.Bundle
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import android.view.View
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
class MainActivity : Activity() {
    private lateinit var surface: EngineSurface
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        surface = EngineSurface(this)
        setContentView(surface)
        window.decorView.systemUiVisibility = (View.SYSTEM_UI_FLAG_FULLSCREEN or
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY)
    }
    override fun onResume() { super.onResume(); if (::surface.isInitialized) {
        surface.onResume(); surface.queueEvent { NativeBridge.nativeResume() }
    } }
    override fun onPause() { if (::surface.isInitialized) {
        surface.queueEvent { NativeBridge.nativePause() }; surface.onPause()
    }; super.onPause() }
    private class EngineSurface(context: Activity) : GLSurfaceView(context), GLSurfaceView.Renderer {
        private var ready = false
        init {
            setEGLContextClientVersion(3)
            preserveEGLContextOnPause = true
            setRenderer(this)
            renderMode = RENDERMODE_CONTINUOUSLY
        }
        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) { ready = NativeBridge.nativeInit() }
        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            if (ready) NativeBridge.nativeResize(width, height)
        }
        override fun onDrawFrame(gl: GL10?) { if (ready) NativeBridge.nativeFrame() }
        override fun onTouchEvent(event: MotionEvent): Boolean {
            // Monotonic uptime milliseconds, expressed in nanoseconds without inventing precision.
            val ns = event.eventTime * 1_000_000L
            fun enqueue(i: Int, phase: Int) {
                if (i !in 0 until minOf(event.pointerCount, 10)) return
                val id = event.getPointerId(i); val x = event.getX(i); val y = event.getY(i)
                queueEvent { if (ready) NativeBridge.nativeTouch(ns, id, i, phase, x, y) }
            }
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> enqueue(event.actionIndex, 0)
                MotionEvent.ACTION_MOVE -> for (i in 0 until minOf(event.pointerCount, 10)) enqueue(i, 1)
                MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> enqueue(event.actionIndex, 2)
                MotionEvent.ACTION_CANCEL -> queueEvent { if (ready) NativeBridge.nativeTouch(ns, 0, 0, 3, 0f, 0f) }
            }
            return true
        }
    }
}
