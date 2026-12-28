// GL: lo que se usa de OpenGL 4.3, que ya trae el controlador de la tarjeta gráfica. Los nombres son los de OpenGL.
using System;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;

static class GL
{
    public delegate void N2u(int a, uint b); delegate IntPtr Crea(IntPtr dc, IntPtr otro, int[] que); public delegate void N1(int a); public delegate void N2(int a, int b); public delegate void N3(int a, int b, int c); public delegate void N4(int a, int b, int c, int d); public delegate void N5(int a, int b, int c, int d, int e);
    public delegate void Arreglo(int n, int[] v); public delegate int Da0(); public delegate int Da1(int a); public delegate int DaNombre(int a, [MarshalAs(UnmanagedType.LPStr)] string s);
    public delegate void Fuente(int s, int n, string[] t, int[] largo); public delegate void Mensaje(int s, int max, out int n, StringBuilder t); public delegate void Uno(int s, int que, out int v);
    public delegate void F1(int u, float a); public delegate void F2(int u, float a, float b); public delegate void F3(int u, float a, float b, float c); public delegate void F4(int u, float a, float b, float c, float d); public delegate void Fv(int u, int n, float[] v); public delegate void Mat(int u, int n, bool t, float[] v);
    public delegate void Datos(int que, IntPtr largo, IntPtr v, int uso); public delegate void Pedazo(int que, IntPtr desde, IntPtr largo, IntPtr v); public delegate void Atributo(int i, int n, int tipo, int paso, IntPtr p);
    public delegate void Varias(int modo, IntPtr p, int n, int paso); public delegate void Copia(int a, int b, int c, int d, int e, int f, int g, int h, int que, int filtro); public delegate void Limpia(int que, int cual, uint[] v);

    public static Da0 glCreateProgram; public static Da1 glCreateShader; public static Fuente glShaderSource; public static N1 glCompileShader, glLinkProgram, glUseProgram, glBindVertexArray, glEnableVertexAttribArray, glGenerateMipmap, glActiveTexture, glDeleteShader, glBlendEquation;
    public static N2 glAttachShader, glBindBuffer, glBindFramebuffer, glBindRenderbuffer, glVertexAttribDivisor, glUniform1i; public static N3 glBindBufferBase; public static N4 glUniform3i, glFramebufferRenderbuffer, glRenderbufferStorage; public static N5 glRenderbufferStorageMultisample, glTexStorage2D;
    public static Uno glGetShaderiv, glGetProgramiv; public static Mensaje glGetShaderInfoLog, glGetProgramInfoLog; public static DaNombre glGetUniformLocation;
    public static N2u glUniform1ui; public static F1 glUniform1f; public static F2 glUniform2f; public static F3 glUniform3f; public static F4 glUniform4f; public static Fv glUniform4fv; public static Mat glUniformMatrix4fv;
    public static Arreglo glGenBuffers, glDeleteBuffers, glGenVertexArrays, glGenFramebuffers, glDeleteFramebuffers, glGenRenderbuffers, glDeleteRenderbuffers, glDrawBuffers;
    public static Datos glBufferData; public static Pedazo glBufferSubData; public static Atributo glVertexAttribIPointer; public static Varias glMultiDrawArraysIndirect; public static Copia glBlitFramebuffer; public static Limpia glClearBufferuiv; public static N1 wglSwapIntervalEXT;

    const string O = "opengl32.dll";
    [DllImport(O)] public static extern void glClear(int b);
    [DllImport(O)] public static extern void glClearColor(float r, float g, float b, float a);
    [DllImport(O)] public static extern void glEnable(int c);
    [DllImport(O)] public static extern void glScissor(int x, int y, int an, int al);
    [DllImport(O)] public static extern void glDisable(int c);
    [DllImport(O)] public static extern void glBlendFunc(int a, int b);
    [DllImport(O)] public static extern void glDepthMask(bool s);
    [DllImport(O)] public static extern void glViewport(int x, int y, int w, int h);
    [DllImport(O)] public static extern IntPtr glGetString(int n);
    [DllImport(O)] public static extern int glGetError();
    [DllImport(O)] public static extern void glFinish();
    [DllImport(O)] public static extern void glDrawArrays(int m, int a, int n);
    [DllImport(O)] public static extern void glGenTextures(int n, int[] t);
    [DllImport(O)] public static extern void glDeleteTextures(int n, int[] t);
    [DllImport(O)] public static extern void glBindTexture(int q, int t);
    [DllImport(O)] public static extern void glTexParameteri(int q, int p, int v);
    [DllImport(O)] public static extern void glPixelStorei(int q, int v);
    [DllImport(O)] public static extern void glReadBuffer(int b);
    [DllImport(O)] public static extern void glTexSubImage2D(int q, int n, int x, int y, int w, int h, int f, int t, byte[] v);
    [DllImport(O)] public static extern void glTexSubImage2D(int q, int n, int x, int y, int w, int h, int f, int t, IntPtr v);
    [DllImport(O)] public static extern void glReadPixels(int x, int y, int w, int h, int f, int t, [Out] byte[] v);
    [DllImport(O)] public static extern void glReadPixels(int x, int y, int w, int h, int f, int t, [Out] uint[] v);
    [DllImport(O)] static extern IntPtr wglCreateContext(IntPtr dc);
    [DllImport(O)] static extern bool wglMakeCurrent(IntPtr dc, IntPtr rc);
    [DllImport(O)] static extern IntPtr wglGetProcAddress(string n);
    [StructLayout(LayoutKind.Sequential)] struct Formato { public short Largo, Version; public int Usa; public byte Tipo, Bits; [MarshalAs(UnmanagedType.ByValArray, SizeConst = 13)] public byte[] Color; public byte Fondo, Plantilla, Aux, Capa, Nada; public int M1, M2, M3; }
    [DllImport("gdi32.dll")] static extern int ChoosePixelFormat(IntPtr dc, ref Formato f);
    [DllImport("gdi32.dll")] static extern bool SetPixelFormat(IntPtr dc, int n, ref Formato f);
    [DllImport("gdi32.dll")] public static extern bool SwapBuffers(IntPtr dc);
    [DllImport("user32.dll")] public static extern IntPtr GetDC(IntPtr w);

    // Null si todo salió bien; si no, por qué
    public static string Abrir(IntPtr dc)
    {
        var f = new Formato { Largo = 40, Version = 1, Usa = 0x25, Bits = 32, Color = new byte[13] }; // Ventana, OpenGL y dos imágenes
        SetPixelFormat(dc, ChoosePixelFormat(dc, ref f), ref f);
        IntPtr rc = wglCreateContext(dc); if (rc == IntPtr.Zero || !wglMakeCurrent(dc, rc)) return "Windows no abrió OpenGL.";
        IntPtr crea = wglGetProcAddress("wglCreateContextAttribsARB");
        if (crea != IntPtr.Zero) rc = ((Crea)Marshal.GetDelegateForFunctionPointer(crea, typeof(Crea)))(dc, IntPtr.Zero, new[] { 0x2091, 4, 0x2092, 3, 0x9126, 1, 0 });
        if (crea == IntPtr.Zero || rc == IntPtr.Zero || !wglMakeCurrent(dc, rc)) return "Esta tarjeta gráfica no llega a OpenGL 4.3, de 2012. Si es más nueva, actualiza su controlador.";
        foreach (FieldInfo c in typeof(GL).GetFields(BindingFlags.Static | BindingFlags.Public))
        {
            if (c.IsLiteral) continue;
            IntPtr p = wglGetProcAddress(c.Name); if (p == IntPtr.Zero && c.Name != "wglSwapIntervalEXT") return "La tarjeta gráfica no tiene OpenGL 4.3 (le falta " + c.Name + "). Actualiza su controlador.";
            if (p != IntPtr.Zero) c.SetValue(null, Marshal.GetDelegateForFunctionPointer(p, c.FieldType));
        }
        return null;
    }
    public static string Tarjeta { get { return Marshal.PtrToStringAnsi(glGetString(0x1F01)) + ", OpenGL " + Marshal.PtrToStringAnsi(glGetString(0x1F02)); } }

    public static int Programa(string puntos, string color)
    {
        int p = glCreateProgram();
        for (int k = 0; k < 2; k++)
        {
            int s = glCreateShader(k == 0 ? 0x8B31 : 0x8B30), v; glShaderSource(s, 1, new[] { k == 0 ? puntos : color }, null); glCompileShader(s); glGetShaderiv(s, 0x8B81, out v);
            if (v == 0) { int n; var t = new StringBuilder(4000); glGetShaderInfoLog(s, 4000, out n, t); throw new Exception(t.ToString()); }
            glAttachShader(p, s); glDeleteShader(s);
        }
        int bien; glLinkProgram(p); glGetProgramiv(p, 0x8B82, out bien);
        if (bien == 0) { int n; var t = new StringBuilder(4000); glGetProgramInfoLog(p, 4000, out n, t); throw new Exception(t.ToString()); }
        return p;
    }
    public static int Uno1(Arreglo g) { var v = new int[1]; g(1, v); return v[0]; }
    public static int Textura() { var v = new int[1]; glGenTextures(1, v); return v[0]; }
    public static void Sube(int que, int b, Array v, int bytes, int uso)
    {
        glBindBuffer(que, b); GCHandle h = GCHandle.Alloc(v, GCHandleType.Pinned);
        try { glBufferData(que, (IntPtr)bytes, h.AddrOfPinnedObject(), uso); } finally { h.Free(); }
    }
}
