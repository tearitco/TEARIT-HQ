/* bv_gpu_win.h - the Windows twin of the EGL and GLES3 headers for bv_gpu_raymarch.c (2026-12-24). Included only there, only under _WIN32.
 *
 * The engine asks for an off-screen GLES3 context through EGL. Here the same few egl* calls are answered with WGL on the graphics driver's own OpenGL (a hidden
 * window, never shown), and the gl* calls are pointers looked up in that driver. The shader and all drawing code stay the ones Linux runs.
 * Not ANGLE: its Direct3D backend allows 1024 fragment uniform vectors and bv_raymarch.frag needs more (measured 2026-12-24, AMD). The driver must accept
 * "#version 300 es" (GL_ARB_ES3_compatibility, OpenGL 4.3 and later). Link: -lopengl32 -lgdi32. */
#ifndef BV_GPU_WIN_H
#define BV_GPU_WIN_H
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/glcorearb.h>
#include <string.h>

#define BV_GL_LIST(X) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
    X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) X(PFNGLBINDTEXTUREPROC, glBindTexture) X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) X(PFNGLCLEARPROC, glClear) X(PFNGLCLEARCOLORPROC, glClearColor) \
    X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLCREATESHADERPROC, glCreateShader) \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) \
    X(PFNGLDELETESHADERPROC, glDeleteShader) X(PFNGLDELETETEXTURESPROC, glDeleteTextures) X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
    X(PFNGLDISABLEPROC, glDisable) X(PFNGLDRAWARRAYSPROC, glDrawArrays) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) X(PFNGLGENTEXTURESPROC, glGenTextures) \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(PFNGLGETERRORPROC, glGetError) X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLPIXELSTOREIPROC, glPixelStorei) \
    X(PFNGLREADPIXELSPROC, glReadPixels) X(PFNGLRENDERBUFFERSTORAGEPROC, glRenderbufferStorage) X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLTEXIMAGE2DPROC, glTexImage2D) X(PFNGLTEXIMAGE3DPROC, glTexImage3D) X(PFNGLTEXPARAMETERIPROC, glTexParameteri) \
    X(PFNGLTEXSTORAGE3DPROC, glTexStorage3D) X(PFNGLTEXSUBIMAGE2DPROC, glTexSubImage2D) X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D) \
    X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLUNIFORM1IPROC, glUniform1i) X(PFNGLUNIFORM1IVPROC, glUniform1iv) X(PFNGLUNIFORM2FPROC, glUniform2f) \
    X(PFNGLUNIFORM2FVPROC, glUniform2fv) X(PFNGLUNIFORM2IPROC, glUniform2i) X(PFNGLUNIFORM3FPROC, glUniform3f) X(PFNGLUNIFORM3FVPROC, glUniform3fv) \
    X(PFNGLUNIFORM3IPROC, glUniform3i) X(PFNGLUNIFORM3IVPROC, glUniform3iv) X(PFNGLUNIFORM4FPROC, glUniform4f) X(PFNGLUNIFORM4FVPROC, glUniform4fv) \
    X(PFNGLUNIFORM4IVPROC, glUniform4iv) X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLVIEWPORTPROC, glViewport)

#define BV_GL_DECL(t, n) static t p_##n;
BV_GL_LIST(BV_GL_DECL)
#undef BV_GL_DECL

/* ---- the egl* calls the engine makes ---- */
typedef void *EGLDisplay;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef void *EGLConfig;
typedef int EGLint;
typedef unsigned int EGLBoolean;
typedef EGLDisplay (*PFNEGLGETPLATFORMDISPLAYEXTPROC)(unsigned int, void *, const EGLint *);
#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_DEFAULT_DISPLAY ((void *)0)
#define EGL_PLATFORM_SURFACELESS_MESA 0
#define EGL_VENDOR 0
#define EGL_OPENGL_ES_API 0
#define EGL_SURFACE_TYPE 0
#define EGL_PBUFFER_BIT 1
#define EGL_RENDERABLE_TYPE 0
#define EGL_OPENGL_ES2_BIT 4
#define EGL_RED_SIZE 0
#define EGL_GREEN_SIZE 0
#define EGL_BLUE_SIZE 0
#define EGL_ALPHA_SIZE 0
#define EGL_CONTEXT_CLIENT_VERSION 0
#define EGL_NONE 0

static HWND bv_wgl_win;
static HDC bv_wgl_dc;

static void *bv_wgl_proc(const char *name) {
    void *p = (void *)wglGetProcAddress(name);
    if (!p || p == (void *)1 || p == (void *)2 || p == (void *)3 || p == (void *)-1) p = (void *)GetProcAddress(GetModuleHandleA("opengl32.dll"), name);
    return p;
}
static void *eglGetProcAddress(const char *name) { (void)name; return 0; }   /* no EGL platform extensions: the caller falls back to eglGetDisplay */
static EGLDisplay eglGetDisplay(void *native) { (void)native; return (EGLDisplay)1; }
static EGLint eglGetError(void) { return (EGLint)GetLastError(); }
static EGLBoolean eglInitialize(EGLDisplay d, EGLint *major, EGLint *minor) {
    (void)d;
    bv_wgl_win = CreateWindowExA(0, "STATIC", "bv_gpu", WS_POPUP, 0, 0, 8, 8, 0, 0, GetModuleHandleA(0), 0);
    if (!bv_wgl_win) return 0;
    bv_wgl_dc = GetDC(bv_wgl_win);
    PIXELFORMATDESCRIPTOR pfd; memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd; pfd.nVersion = 1; pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL; pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32;
    int format = ChoosePixelFormat(bv_wgl_dc, &pfd);
    if (!format || !SetPixelFormat(bv_wgl_dc, format, &pfd)) return 0;
    if (major) *major = 1;
    if (minor) *minor = 4;
    return 1;
}
static const char *eglQueryString(EGLDisplay d, EGLint name) { (void)d; (void)name; return "WGL"; }
static EGLBoolean eglBindAPI(unsigned int api) { (void)api; return 1; }
static EGLBoolean eglChooseConfig(EGLDisplay d, const EGLint *a, EGLConfig *cfg, EGLint size, EGLint *n) { (void)d; (void)a; (void)size; *cfg = 0; *n = 1; return 1; }
static EGLContext eglCreateContext(EGLDisplay d, EGLConfig c, EGLContext share, const EGLint *a) {
    (void)d; (void)c; (void)share; (void)a;
    typedef HGLRC (WINAPI *create_t)(HDC, HGLRC, const int *);
    HGLRC first = wglCreateContext(bv_wgl_dc);
    if (!first || !wglMakeCurrent(bv_wgl_dc, first)) return 0;
    create_t create = (create_t)(void *)wglGetProcAddress("wglCreateContextAttribsARB");
    static const int want[] = { 0x2091, 4, 0x2092, 3, 0 };     /* major 4, minor 3 */
    HGLRC ctx = create ? create(bv_wgl_dc, 0, want) : 0;
    wglMakeCurrent(0, 0);
    if (!ctx) return (EGLContext)first;
    wglDeleteContext(first);
    return (EGLContext)ctx;
}
static EGLBoolean eglMakeCurrent(EGLDisplay d, EGLSurface draw, EGLSurface read, EGLContext ctx) {
    (void)d; (void)draw; (void)read;
    if (!ctx) return wglMakeCurrent(0, 0) != 0;
    if (!wglMakeCurrent(bv_wgl_dc, (HGLRC)ctx)) return 0;
    if (!p_glViewport) {
        int missing = 0;
#define BV_GL_LOAD(t, n) p_##n = (t)bv_wgl_proc(#n); if (!p_##n) missing++;
        BV_GL_LIST(BV_GL_LOAD)
#undef BV_GL_LOAD
        if (missing) return 0;
    }
    return 1;
}
static EGLBoolean eglDestroyContext(EGLDisplay d, EGLContext ctx) { (void)d; return wglDeleteContext((HGLRC)ctx) != 0; }
static EGLBoolean eglTerminate(EGLDisplay d) {
    (void)d;
    wglMakeCurrent(0, 0);
    if (bv_wgl_win) { ReleaseDC(bv_wgl_win, bv_wgl_dc); DestroyWindow(bv_wgl_win); bv_wgl_win = 0; bv_wgl_dc = 0; }
    return 1;
}

#define glActiveTexture p_glActiveTexture
#define glAttachShader p_glAttachShader
#define glBindFramebuffer p_glBindFramebuffer
#define glBindRenderbuffer p_glBindRenderbuffer
#define glBindTexture p_glBindTexture
#define glBindVertexArray p_glBindVertexArray
#define glCheckFramebufferStatus p_glCheckFramebufferStatus
#define glClear p_glClear
#define glClearColor p_glClearColor
#define glCompileShader p_glCompileShader
#define glCreateProgram p_glCreateProgram
#define glCreateShader p_glCreateShader
#define glDeleteFramebuffers p_glDeleteFramebuffers
#define glDeleteProgram p_glDeleteProgram
#define glDeleteRenderbuffers p_glDeleteRenderbuffers
#define glDeleteShader p_glDeleteShader
#define glDeleteTextures p_glDeleteTextures
#define glDeleteVertexArrays p_glDeleteVertexArrays
#define glDisable p_glDisable
#define glDrawArrays p_glDrawArrays
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glGenFramebuffers p_glGenFramebuffers
#define glGenRenderbuffers p_glGenRenderbuffers
#define glGenTextures p_glGenTextures
#define glGenVertexArrays p_glGenVertexArrays
#define glGetError p_glGetError
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glGetProgramiv p_glGetProgramiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glGetShaderiv p_glGetShaderiv
#define glGetUniformLocation p_glGetUniformLocation
#define glLinkProgram p_glLinkProgram
#define glPixelStorei p_glPixelStorei
#define glReadPixels p_glReadPixels
#define glRenderbufferStorage p_glRenderbufferStorage
#define glShaderSource p_glShaderSource
#define glTexImage2D p_glTexImage2D
#define glTexImage3D p_glTexImage3D
#define glTexParameteri p_glTexParameteri
#define glTexStorage3D p_glTexStorage3D
#define glTexSubImage2D p_glTexSubImage2D
#define glTexSubImage3D p_glTexSubImage3D
#define glUniform1f p_glUniform1f
#define glUniform1i p_glUniform1i
#define glUniform1iv p_glUniform1iv
#define glUniform2f p_glUniform2f
#define glUniform2fv p_glUniform2fv
#define glUniform2i p_glUniform2i
#define glUniform3f p_glUniform3f
#define glUniform3fv p_glUniform3fv
#define glUniform3i p_glUniform3i
#define glUniform3iv p_glUniform3iv
#define glUniform4f p_glUniform4f
#define glUniform4fv p_glUniform4fv
#define glUniform4iv p_glUniform4iv
#define glUseProgram p_glUseProgram
#define glViewport p_glViewport
#endif
