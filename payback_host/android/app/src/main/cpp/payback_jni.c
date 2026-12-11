/* payback_jni.c - puente JNI entre la actividad de Android y el motor nativo (engine.h). SIN COMPILAR NI PROBAR en Android. */
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"

#define JNI(ret,name) JNIEXPORT ret JNICALL Java_com_example_payback_MainActivity_##name
JNI(jlong, nativeCreate)(JNIEnv *env, jobject self, jstring appDir, jstring docsDir, jboolean lifted){
  (void)self; const char *a=(*env)->GetStringUTFChars(env,appDir,NULL), *d=(*env)->GetStringUTFChars(env,docsDir,NULL);
  EngineConfig cfg={a,d,lifted?1:0,1,NULL,1};          /* skip_media=1 (sin video/musica de streaming por ahora), audio activado */
  Engine *e=engine_create(&cfg);
  (*env)->ReleaseStringUTFChars(env,appDir,a); (*env)->ReleaseStringUTFChars(env,docsDir,d);
  return (jlong)(intptr_t)e;
}
JNI(jint, nativeRunFrame)(JNIEnv *env, jobject self, jlong h){ (void)env;(void)self; return engine_run_frame((Engine*)(intptr_t)h); }
JNI(void, nativeBlit)(JNIEnv *env, jobject self, jlong h, jobject buf){
  (void)self; uint32_t *dst=(uint32_t*)(*env)->GetDirectBufferAddress(env,buf); if(dst) engine_blit_rgba((Engine*)(intptr_t)h,dst);
}
JNI(void, nativeTouch)(JNIEnv *env, jobject self, jlong h, jint slot, jint down, jint x, jint y){ (void)env;(void)self; engine_touch((Engine*)(intptr_t)h,slot,down,x,y); }
JNI(void, nativeAccel)(JNIEnv *env, jobject self, jlong h, jdouble x, jdouble y, jdouble z){ (void)env;(void)self; engine_set_accel((Engine*)(intptr_t)h,x,y,z); }
JNI(jint, nativeAudio)(JNIEnv *env, jobject self, jlong h, jshortArray out, jint frames){
  (void)self;
  if(!h || !out || frames <= 0) return 0;
  jshort *dst = (*env)->GetPrimitiveArrayCritical(env, out, NULL);
  if(!dst) return 0;
  int n = engine_audio_render((Engine*)(intptr_t)h, (int16_t*)dst, frames);
  (*env)->ReleasePrimitiveArrayCritical(env, out, dst, 0);
  return n;
}
JNI(jint, nativeAudioRate)(JNIEnv *env, jobject self, jlong h){ (void)env;(void)self; return engine_audio_rate((Engine*)(intptr_t)h); }
JNI(void, nativeDestroy)(JNIEnv *env, jobject self, jlong h){ (void)env;(void)self; engine_destroy((Engine*)(intptr_t)h); }
