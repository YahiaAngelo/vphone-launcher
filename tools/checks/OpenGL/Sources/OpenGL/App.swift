// Is a picture that OpenGL ES draws the right way up? `ios run tools/checks/OpenGL` ends with OPENGL OK; that is what OpenGL itself reads back, so look at the screen too:
// red above (cleared), then from left to right in the lower part: a green arrow that points up (drawn), and the same arrow by way of a texture (yellow).
import OpenGLES
import QuartzCore
import SwiftUI
import UIKit

final class Drawing: UIView {
    override class var layerClass: AnyClass { CAEAGLLayer.self }
    let gl = EAGLContext(api: .openGLES2)!
    var done = false
    func shader(_ kind: Int32, _ text: String) -> GLuint {
        let s = glCreateShader(GLenum(kind)); text.withCString { var p: UnsafePointer<GLchar>? = $0; glShaderSource(s, 1, &p, nil) }; glCompileShader(s)
        var ok: GLint = 0; glGetShaderiv(s, GLenum(GL_COMPILE_STATUS), &ok); if ok == 0 { print("OPENGL WRONG: a shader is refused") }; return s
    }
    func program(_ pixel: String) -> GLuint {
        let p = glCreateProgram(); glAttachShader(p, shader(GL_VERTEX_SHADER, "attribute vec4 at; varying highp vec2 uv; void main() { gl_Position = vec4(at.xy, 0.0, 1.0); uv = at.zw; }"))
        glAttachShader(p, shader(GL_FRAGMENT_SHADER, "varying highp vec2 uv; uniform sampler2D pic; uniform lowp vec4 tint; void main() { \(pixel) }")); glBindAttribLocation(p, 0, "at"); glLinkProgram(p); return p
    }
    func draw(_ p: GLuint, _ v: [GLfloat], _ tint: [GLfloat]) {
        glUseProgram(p); glUniform4f(glGetUniformLocation(p, "tint"), tint[0], tint[1], tint[2], 1); glEnableVertexAttribArray(0)
        v.withUnsafeBufferPointer { glVertexAttribPointer(0, 4, GLenum(GL_FLOAT), 0, 0, $0.baseAddress); glDrawArrays(GLenum(GL_TRIANGLES), 0, GLsizei(v.count / 4)) }
    }
    func at(_ x: Int, _ y: Int) -> [UInt8] { var c = [UInt8](repeating: 0, count: 4); glReadPixels(GLint(x), GLint(y), 1, 1, GLenum(GL_RGBA), GLenum(GL_UNSIGNED_BYTE), &c); return c }
    override func layoutSubviews() {
        guard !done, bounds.width > 0 else { return }; done = true; contentScaleFactor = UIScreen.main.scale; EAGLContext.setCurrent(gl)
        var frame: GLuint = 0, color: GLuint = 0, w: GLint = 0, h: GLint = 0; glGenFramebuffers(1, &frame); glBindFramebuffer(GLenum(GL_FRAMEBUFFER), frame); glGenRenderbuffers(1, &color); glBindRenderbuffer(GLenum(GL_RENDERBUFFER), color)
        gl.renderbufferStorage(Int(GL_RENDERBUFFER), from: layer as? EAGLDrawable); glFramebufferRenderbuffer(GLenum(GL_FRAMEBUFFER), GLenum(GL_COLOR_ATTACHMENT0), GLenum(GL_RENDERBUFFER), color)
        glGetRenderbufferParameteriv(GLenum(GL_RENDERBUFFER), GLenum(GL_RENDERBUFFER_WIDTH), &w); glGetRenderbufferParameteriv(GLenum(GL_RENDERBUFFER), GLenum(GL_RENDERBUFFER_HEIGHT), &h)
        let plain = program("gl_FragColor = tint;"), copy = program("gl_FragColor = texture2D(pic, uv) * tint;"), arrow: [GLfloat] = [-1, -1, 0, 0, 1, -1, 0, 0, 0, 1, 0, 0]
        // an arrow in a picture of its own
        var side: GLuint = 0, pic: GLuint = 0; glGenFramebuffers(1, &side); glGenTextures(1, &pic); glBindTexture(GLenum(GL_TEXTURE_2D), pic); glTexImage2D(GLenum(GL_TEXTURE_2D), 0, GL_RGBA, 256, 256, 0, GLenum(GL_RGBA), GLenum(GL_UNSIGNED_BYTE), nil)
        for k in [GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER] { glTexParameteri(GLenum(GL_TEXTURE_2D), GLenum(k), GL_LINEAR) }; for k in [GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T] { glTexParameteri(GLenum(GL_TEXTURE_2D), GLenum(k), GL_CLAMP_TO_EDGE) }
        glBindFramebuffer(GLenum(GL_FRAMEBUFFER), side); glFramebufferTexture2D(GLenum(GL_FRAMEBUFFER), GLenum(GL_COLOR_ATTACHMENT0), GLenum(GL_TEXTURE_2D), pic, 0); glViewport(0, 0, 256, 256); glClearColor(0, 0, 0, 1); glClear(GLbitfield(GL_COLOR_BUFFER_BIT)); draw(plain, arrow, [1, 1, 0])
        // the screen
        glBindFramebuffer(GLenum(GL_FRAMEBUFFER), frame); glViewport(0, 0, w, h); glClearColor(0, 0, 1, 1); glClear(GLbitfield(GL_COLOR_BUFFER_BIT))
        glEnable(GLenum(GL_SCISSOR_TEST)); glScissor(0, h * 3 / 4, w, h - h * 3 / 4); glClearColor(1, 0, 0, 1); glClear(GLbitfield(GL_COLOR_BUFFER_BIT)); glDisable(GLenum(GL_SCISSOR_TEST))
        draw(plain, [-0.9, -0.5, 0, 0, -0.1, -0.5, 0, 0, -0.5, 0.2, 0, 0], [0, 1, 0])
        glBindTexture(GLenum(GL_TEXTURE_2D), pic); draw(copy, [0.1, -0.5, 0, 0, 0.9, -0.5, 1, 0, 0.1, 0.2, 0, 1, 0.9, -0.5, 1, 0, 0.9, 0.2, 1, 1, 0.1, 0.2, 0, 1], [1, 1, 1])
        let up = at(Int(w) / 2, Int(h) - 10), down = at(Int(w) / 2, 10), foot = at(Int(w) * 3 / 10, Int(h) * 27 / 100), copied = at(Int(w) * 8 / 10, Int(h) * 27 / 100), e = glGetError()
        glBindRenderbuffer(GLenum(GL_RENDERBUFFER), color); gl.presentRenderbuffer(Int(GL_RENDERBUFFER))
        let right = up == [255, 0, 0, 255] && down == [0, 0, 255, 255] && foot == [0, 255, 0, 255] && copied[0] > 200 && copied[1] > 200 && e == 0
        print(right ? "OPENGL OK" : "OPENGL WRONG: above \(up), below \(down), the arrow's foot \(foot), of the copy \(copied), error \(e)")
    }
}
struct Shown: UIViewRepresentable { func makeUIView(context: Context) -> Drawing { Drawing() }; func updateUIView(_ v: Drawing, context: Context) {} }
@main struct OpenGLApp: App { var body: some Scene { WindowGroup { Shown().ignoresSafeArea() } } }
