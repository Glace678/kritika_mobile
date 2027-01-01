#include "android_audio.hpp"
#include "core/ui/ui.hpp"
#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cstddef>
#include <algorithm>
using namespace kritika;
namespace {
ui::TouchTracker touch;
ui::Batch2D batch;
ui::UiStore store;
android_shell::AudioOutput audio;
GLuint program{},vao{},vbo{},ibo{};
GLint extent_location=-1;
int width=1,height=1;
const char* vs=R"(#version 300 es
layout(location=0) in vec2 pos;
layout(location=1) in vec4 color;
uniform vec2 extent;
out vec4 tint;
void main(){tint=color;gl_Position=vec4(pos.x/extent.x*2.0-1.0,1.0-pos.y/extent.y*2.0,0.0,1.0);})";
const char* fs=R"(#version 300 es
precision mediump float;
in vec4 tint;
out vec4 frag;
void main(){frag=tint;})";
GLuint compile(GLenum type,const char* source){
    GLuint s=glCreateShader(type);glShaderSource(s,1,&source,nullptr);glCompileShader(s);
    GLint ok{};glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[1024]{};glGetShaderInfoLog(s,sizeof(log),nullptr,log);__android_log_print(ANDROID_LOG_ERROR,"ActionEngine","%s",log);glDeleteShader(s);return 0;}
    return s;
}
void release_gl() {
    if(program)glDeleteProgram(program);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(ibo)glDeleteBuffers(1,&ibo);
    program=vao=vbo=ibo=0;
}
bool initialize(){
    program=vao=vbo=ibo=0; // New context, old IDs are invalid.
    const GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);
    if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return false;}
    program=glCreateProgram();glAttachShader(program,a);glAttachShader(program,b);glLinkProgram(program);
    glDeleteShader(a);glDeleteShader(b);GLint ok{};glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok){glDeleteProgram(program);program=0;return false;}
    extent_location=glGetUniformLocation(program,"extent");
    glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);glGenBuffers(1,&ibo);
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(ui::Vertex),reinterpret_cast<const void*>(offsetof(ui::Vertex,x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(ui::Vertex),reinterpret_cast<const void*>(offsetof(ui::Vertex,rgba)));
    const bool valid=glGetError()==GL_NO_ERROR;
    if(!valid){release_gl();return false;}
    (void)audio.start();return true;
}
void frame(){
    if(!program)return;
    glViewport(0,0,width,height);glClearColor(.06f,.11f,.17f,1);glClear(GL_COLOR_BUFFER_BIT);
    const float w=static_cast<float>(width),h=static_cast<float>(height);
    batch.reset({0,0,w,h});const auto model=store.model();
    (void)batch.add_rect({w*.05f,h*.05f,w*.9f,h*.075f},0xff35271bU);
    (void)batch.add_rect({w*.05f,h*.05f,w*.9f*model.primary_fraction,h*.075f},0xffc5d163U);
    (void)batch.add_rect({w*.06f,h*.70f,w*.18f,h*.20f},0xff52402bU);
    (void)batch.add_rect({w*.76f,h*.70f,w*.18f,h*.20f},0xff916c45U);
    if(model.status_flags&1U)(void)batch.add_rect({w*.35f,h*.30f,w*.30f,h*.36f},0xff52402bU);
    for(auto c:touch.contacts())if(c.active)(void)batch.add_rect({c.position.x-12,c.position.y-12,24,24},0xffc5d163U);
    const auto verts=batch.vertices();const auto idx=batch.indices();
    glUseProgram(program);glUniform2f(extent_location,w,h);glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(verts.size_bytes()),verts.data(),GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,static_cast<GLsizeiptr>(idx.size_bytes()),idx.data(),GL_STREAM_DRAW);
    glDrawElements(GL_TRIANGLES,static_cast<GLsizei>(idx.size()),GL_UNSIGNED_SHORT,nullptr);
}
}
extern "C" JNIEXPORT jboolean JNICALL Java_dev_kritika_engine_NativeBridge_nativeInit(JNIEnv*,jobject){return initialize()?JNI_TRUE:JNI_FALSE;}
extern "C" JNIEXPORT void JNICALL Java_dev_kritika_engine_NativeBridge_nativeResize(JNIEnv*,jobject,jint w,jint h){if(w>0&&h>0){width=w;height=h;}}
extern "C" JNIEXPORT void JNICALL Java_dev_kritika_engine_NativeBridge_nativeFrame(JNIEnv*,jobject){frame();}
extern "C" JNIEXPORT void JNICALL Java_dev_kritika_engine_NativeBridge_nativeTouch(JNIEnv*,jobject,jlong ns,jint id,jint index,jint phase,jfloat x,jfloat y){
    if(ns<0||id<0||index<0||phase<0||phase>3)return;
    if(touch.on_touch({static_cast<u64>(ns),static_cast<u32>(id),static_cast<u32>(index),static_cast<TouchPhase>(phase),{x,y}})){
        if(phase==0){audio.request_click();(void)store.dispatch(UiAction::set_value,std::clamp(x/static_cast<float>(width),0.0f,1.0f));if(x>static_cast<float>(width)*.75f)(void)store.dispatch(UiAction::show_panel);}
        if(phase==2)(void)store.dispatch(UiAction::hide_panel);
    }
}
extern "C" JNIEXPORT void JNICALL Java_dev_kritika_engine_NativeBridge_nativePause(JNIEnv*,jobject){audio.stop();touch=ui::TouchTracker{};}
extern "C" JNIEXPORT void JNICALL Java_dev_kritika_engine_NativeBridge_nativeResume(JNIEnv*,jobject){(void)audio.start();}
extern "C" JNIEXPORT void JNICALL Java_dev_kritika_engine_NativeBridge_nativeRelease(JNIEnv*,jobject){audio.stop();release_gl();}
