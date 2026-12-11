// the offline syntax check's JNI stub: the JNIEnv surface android_main.cpp touches.
#ifndef _FXSTUB_JNI
#define _FXSTUB_JNI
#include <stdint.h>
#include <stdarg.h>
typedef uint8_t jboolean; typedef int32_t jint; typedef int64_t jlong;
typedef jint jsize;
typedef struct _jobject* jobject; typedef jobject jclass; typedef jobject jstring; typedef jobject jarray;
typedef jobject jintArray; typedef jobject jobjectArray; typedef jobject jbyteArray; typedef jobject jfloatArray;
typedef void* jmethodID; typedef void* jfieldID;
typedef struct { const char* name; const char* sig; void* fnPtr; } JNINativeMethod;
typedef union { int v; } jvalue;
struct JNIEnv_ {
    jclass GetObjectClass(jobject);
    jclass FindClass(const char*);
    jstring NewStringUTF(const char*);
    const char* GetStringUTFChars(jstring, jboolean*);
    void ReleaseStringUTFChars(jstring, const char*);
    jint CallIntMethod(jobject, jmethodID, ...);
    jobject CallObjectMethod(jobject, jmethodID, ...);
    void CallVoidMethod(jobject, jmethodID, ...);
    jboolean CallBooleanMethod(jobject, jmethodID, ...);
    jlong CallLongMethod(jobject, jmethodID, ...);
    void CallVoidMethodV(jobject, jmethodID, va_list);
    void CallStaticVoidMethod(jclass, jmethodID, ...);
    void CallStaticVoidMethodV(jclass, jmethodID, va_list);
    jint CallStaticIntMethod(jclass, jmethodID, ...);
    jint CallStaticIntMethodV(jclass, jmethodID, va_list);
    jobject CallStaticObjectMethod(jclass, jmethodID, ...);
    jobject CallStaticObjectMethodV(jclass, jmethodID, va_list);
    jboolean CallStaticBooleanMethod(jclass, jmethodID, ...);
    jlong CallStaticLongMethod(jclass, jmethodID, ...);
    jmethodID GetMethodID(jclass, const char*, const char*);
    jmethodID GetStaticMethodID(jclass, const char*, const char*);
    jobject NewGlobalRef(jobject);
    void DeleteGlobalRef(jobject);
    void DeleteLocalRef(jobject);
    jfieldID GetFieldID(jclass, const char*, const char*);
    jint GetIntField(jobject, jfieldID);
    void SetIntField(jobject, jfieldID, jint);
    jfieldID GetStaticFieldID(jclass, const char*, const char*);
    jobject GetStaticObjectField(jclass, jfieldID);
    void RegisterNatives(jclass, const JNINativeMethod*, jint);
    jboolean ExceptionCheck();
    void ExceptionClear();
    void ExceptionDescribe();
    jint GetArrayLength(jarray);
    jobject GetObjectArrayElement(jobjectArray, jint);
    void SetObjectArrayElement(jobjectArray, jint, jobject);
    jobjectArray NewObjectArray(jsize, jclass, jobject);
    jintArray NewIntArray(jint);
    void SetIntArrayRegion(jintArray, jint, jint, const jint*);
    void GetIntArrayRegion(jintArray, jint, jint, jint*);
    jint* GetIntArrayElements(jintArray, jboolean*);
    void ReleaseIntArrayElements(jintArray, jint*, jint);
    jbyteArray NewByteArray(jint);
    void SetByteArrayRegion(jbyteArray, jint, jint, const signed char*);
};
typedef struct JNIEnv_ JNIEnv;
struct JavaVM_ { int AttachCurrentThread(JNIEnv**, void*); int DetachCurrentThread(void); int GetEnv(JNIEnv**, jint); };
typedef struct JavaVM_ JavaVM;
#define JNIEXPORT
#define JNI_TRUE 1
#define JNI_FALSE 0
#endif
