#include "overlay_draw.h"

#include "label_texture.h"

#include <wx/bitmap.h>
#include <wx/dcmemory.h>
#include <wx/image.h>

#include <algorithm>
#include <cmath>
#include <vector>

#if defined(__WXMSW__)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// windows.h redefine DrawText como DrawTextW; o wxDC volta a ter DrawText.
#include <wx/msw/winundef.h>
#endif

// OpenCPN no Android desenha o overlay com OpenGL ES 2. Não há glBegin,
// GL_QUADS, pilha de matrizes nem GL_CLAMP. O desktop continua no perfil
// de compatibilidade.
#if defined(__OCPN__ANDROID__) || defined(USE_ANDROID_GLES2) || defined(ocpnUSE_GLES)
#define LOP_GLES2 1
#include <GLES2/gl2.h>
#else
#include <GL/gl.h>
#endif

namespace lop {
namespace {

// Label colours: only text and box are used by the copied rasteriser.
struct Palette {
    wxColour text;
    wxColour label_bg;
};

double SafeScale(double scale) { return std::isfinite(scale) && scale > 0.0 ? scale : 1.0; }

int ScaledPx(int value, double scale) {
    return std::max(1, static_cast<int>(std::lround(static_cast<double>(value) * SafeScale(scale))));
}

wxColour Colour(Rgb rgb) { return wxColour(rgb.r, rgb.g, rgb.b); }

Palette LabelPalette(ChartScheme scheme) {
    const BorderColours colours = BorderColoursFor(scheme);
    return {Colour(colours.label_text), Colour(colours.label_fill)};
}

struct LabelBitmap {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;
};

LabelBitmap RasterizeLabel(const wxString& text, const wxFont& font, const Palette& colors, double scale) {
    LabelBitmap image;
    if (text.empty()) {
        return image;
    }
    wxBitmap probe(8, 8, 24);
    wxMemoryDC dc(probe);
    dc.SetFont(font);
    wxCoord text_w = 0;
    wxCoord text_h = 0;
    dc.GetTextExtent(text, &text_w, &text_h);
    dc.SelectObject(wxNullBitmap);
    const int pad = ScaledPx(3, scale);

    // No wxQt (Android) o GetTextExtent devolve menos do que o DrawText pinta, e o
    // texto saía cortado ("2 N"). Desenha primeiro num bitmap folgado, procura a
    // tinta de verdade e só então monta a caixinha com o tamanho certo.
    int font_px = font.GetPixelSize().GetHeight();
    if (font_px <= 0) {
        font_px = std::max(1, static_cast<int>(text_h));
    }
    const int big_w = std::max(static_cast<int>(text_w) * 2 + pad * 2, font_px * 4);
    const int big_h = std::max(static_cast<int>(text_h) * 2 + pad * 2, font_px * 4);
    // Região que a tinta ocupa, relativa ao ponto de desenho do texto. Começa na
    // caixa medida; só cresce se houver tinta fora dela (desktop fica igual).
    int ink_x0 = 0;
    int ink_y0 = 0;
    int ink_x1 = static_cast<int>(text_w);
    int ink_y1 = static_cast<int>(text_h);
#if defined(__OCPN__ANDROID__) || defined(__WXQT__)
    {
        wxBitmap big(big_w, big_h, 24);
        dc.SelectObject(big);
        dc.SetBackground(wxBrush(colors.label_bg));
        dc.Clear();
        dc.SetTextForeground(colors.text);
        dc.DrawText(text, pad, pad);
        dc.SelectObject(wxNullBitmap);
        wxImage scan = big.ConvertToImage();
        const unsigned char* px = scan.GetData();
        if (px && scan.GetWidth() == big_w && scan.GetHeight() == big_h) {
            const unsigned char bg_r = colors.label_bg.Red();
            const unsigned char bg_g = colors.label_bg.Green();
            const unsigned char bg_b = colors.label_bg.Blue();
            for (int row = 0; row < big_h; ++row) {
                for (int col = 0; col < big_w; ++col) {
                    const unsigned char* p = px + (static_cast<size_t>(row) * big_w + col) * 3;
                    if (p[0] == bg_r && p[1] == bg_g && p[2] == bg_b) {
                        continue;
                    }
                    ink_x0 = std::min(ink_x0, col - pad);
                    ink_y0 = std::min(ink_y0, row - pad);
                    ink_x1 = std::max(ink_x1, col - pad + 1);
                    ink_y1 = std::max(ink_y1, row - pad + 1);
                }
            }
        }
    }
#else
    (void)big_w;
    (void)big_h;
#endif
    image.width = std::max(1, (ink_x1 - ink_x0) + pad * 2);
    image.height = std::max(1, (ink_y1 - ink_y0) + pad * 2);

    wxBitmap bitmap(image.width, image.height, 24);
    dc.SelectObject(bitmap);
    dc.SetBackground(wxBrush(colors.label_bg));
    dc.Clear();
    dc.SetPen(wxPen(colors.text));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawRoundedRectangle(0, 0, image.width, image.height, ScaledPx(3, scale));
    dc.SetTextForeground(colors.text);
    dc.DrawText(text, pad - ink_x0, pad - ink_y0);
    dc.SelectObject(wxNullBitmap);

    wxImage raw = bitmap.ConvertToImage();
    const unsigned char* rgb = raw.GetData();
    if (!rgb) {
        image.width = 0;
        image.height = 0;
        return image;
    }
    image.rgba.resize(static_cast<size_t>(image.width * image.height * 4));
    for (int i = 0; i < image.width * image.height; ++i) {
        image.rgba[static_cast<size_t>(i * 4)] = rgb[i * 3];
        image.rgba[static_cast<size_t>(i * 4 + 1)] = rgb[i * 3 + 1];
        image.rgba[static_cast<size_t>(i * 4 + 2)] = rgb[i * 3 + 2];
        image.rgba[static_cast<size_t>(i * 4 + 3)] = 235;
    }
    return image;
}

#if !defined(LOP_GLES2)

void DrawGlLabel(const wxString& text, int x, int y, const wxFont& font, const Palette& colors, double scale) {
    const LabelBitmap image = RasterizeLabel(text, font, colors, scale);
    if (image.width <= 0 || image.rgba.empty()) {
        return;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    GLint unpack_alignment = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    glEnable(GL_TEXTURE_2D);
    glColor4ub(255, 255, 255, 255);
    // (x, y) é o topo-esquerdo da caixinha. A primeira linha do wxImage fica em
    // t = 0, então o topo da tela amostra t = 0. Ver LabelTextureCoord.
    const int right = x + image.width;
    const int bottom = y + image.height;
    const LabelTexCoord top_left = LabelTextureCoord(LabelScreenCorner::TopLeft);
    const LabelTexCoord top_right = LabelTextureCoord(LabelScreenCorner::TopRight);
    const LabelTexCoord bottom_right = LabelTextureCoord(LabelScreenCorner::BottomRight);
    const LabelTexCoord bottom_left = LabelTextureCoord(LabelScreenCorner::BottomLeft);
    glBegin(GL_QUADS);
    glTexCoord2f(top_left.s, top_left.t);
    glVertex2i(x, y);
    glTexCoord2f(top_right.s, top_right.t);
    glVertex2i(right, y);
    glTexCoord2f(bottom_right.s, bottom_right.t);
    glVertex2i(right, bottom);
    glTexCoord2f(bottom_left.s, bottom_left.t);
    glVertex2i(x, bottom);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);
    glDeleteTextures(1, &texture);
}

class GlRestore {
public:
    GlRestore(int width, int height) {
        glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT |
                     GL_TRANSFORM_BIT);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0, width, height, 0, -1, 1);
        // Uma matriz de textura deixada pelo OpenCPN voltaria a inverter o T.
        glMatrixMode(GL_TEXTURE);
        glPushMatrix();
        glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_LINE_SMOOTH);
        glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    }

    ~GlRestore() {
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_TEXTURE);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopAttrib();
    }
};

#else  // LOP_GLES2

struct GlesVertex {
    float x = 0.f;
    float y = 0.f;
    float r = 0.f;
    float g = 0.f;
    float b = 0.f;
    float a = 0.f;
    float s = 0.f;
    float t = 0.f;
};

const char* kGlesVertexShader = R"glsl(
attribute vec2 a_position;
attribute vec4 a_color;
attribute vec2 a_tex;
uniform mat4 u_projection;
varying vec4 v_color;
varying vec2 v_tex;
void main() {
    gl_Position = u_projection * vec4(a_position, 0.0, 1.0);
    v_color = a_color;
    v_tex = a_tex;
}
)glsl";

const char* kGlesFragmentShader = R"glsl(
precision mediump float;
varying vec4 v_color;
varying vec2 v_tex;
uniform sampler2D u_texture;
uniform float u_textured;
void main() {
    if (u_textured > 0.5) {
        gl_FragColor = v_color * texture2D(u_texture, v_tex);
    } else {
        gl_FragColor = v_color;
    }
}
)glsl";

GLuint CompileGlesShader(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint GlesProgram() {
    static GLuint program = 0;
    if (program != 0 && glIsProgram(program)) {
        return program;
    }
    program = 0;
    const GLuint vertex = CompileGlesShader(GL_VERTEX_SHADER, kGlesVertexShader);
    const GLuint fragment = CompileGlesShader(GL_FRAGMENT_SHADER, kGlesFragmentShader);
    if (vertex == 0 || fragment == 0) {
        if (vertex) {
            glDeleteShader(vertex);
        }
        if (fragment) {
            glDeleteShader(fragment);
        }
        return 0;
    }
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_color");
    glBindAttribLocation(program, 2, "a_tex");
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        glDeleteProgram(program);
        program = 0;
    }
    return program;
}

void OrthoScreen(float* matrix, float width, float height) {
    const float left = 0.f;
    const float right = width;
    const float bottom = height;
    const float top = 0.f;
    const float near_plane = -1.f;
    const float far_plane = 1.f;
    for (int i = 0; i < 16; ++i) {
        matrix[i] = 0.f;
    }
    matrix[0] = 2.f / (right - left);
    matrix[5] = 2.f / (top - bottom);
    matrix[10] = -2.f / (far_plane - near_plane);
    matrix[12] = -(right + left) / (right - left);
    matrix[13] = -(top + bottom) / (top - bottom);
    matrix[14] = -(far_plane + near_plane) / (far_plane - near_plane);
    matrix[15] = 1.f;
}

GlesVertex MakeVertex(float x, float y, const wxColour& color, float alpha, float s, float t) {
    GlesVertex vertex;
    vertex.x = x;
    vertex.y = y;
    vertex.r = color.Red() / 255.f;
    vertex.g = color.Green() / 255.f;
    vertex.b = color.Blue() / 255.f;
    vertex.a = alpha;
    vertex.s = s;
    vertex.t = t;
    return vertex;
}

void PushRect(std::vector<GlesVertex>& out, const PxBox& box, const wxColour& color) {
    const float x0 = static_cast<float>(box.x);
    const float y0 = static_cast<float>(box.y);
    const float x1 = static_cast<float>(box.x + box.w);
    const float y1 = static_cast<float>(box.y + box.h);
    const GlesVertex a = MakeVertex(x0, y0, color, 1.f, 0.f, 0.f);
    const GlesVertex b = MakeVertex(x1, y0, color, 1.f, 0.f, 0.f);
    const GlesVertex c = MakeVertex(x0, y1, color, 1.f, 0.f, 0.f);
    const GlesVertex d = MakeVertex(x1, y1, color, 1.f, 0.f, 0.f);
    out.insert(out.end(), {a, b, c, b, d, c});
}

void DrawGlesVertices(const std::vector<GlesVertex>& vertices, bool textured) {
    if (vertices.empty()) {
        return;
    }
    const GLint stride = static_cast<GLint>(sizeof(GlesVertex));
    const char* data = reinterpret_cast<const char*>(vertices.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, data);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, data + sizeof(float) * 2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, data + sizeof(float) * 6);
    const GLint textured_location = glGetUniformLocation(GlesProgram(), "u_textured");
    if (textured_location >= 0) {
        glUniform1f(textured_location, textured ? 1.f : 0.f);
    }
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
}

void DrawGlesLabel(const wxString& text, int x, int y, const wxFont& font, const Palette& colors, double scale) {
    const LabelBitmap image = RasterizeLabel(text, font, colors, scale);
    if (image.width <= 0 || image.rgba.empty()) {
        return;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    GLint unpack_alignment = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    const GLint texture_location = glGetUniformLocation(GlesProgram(), "u_texture");
    if (texture_location >= 0) {
        glUniform1i(texture_location, 0);
    }
    const int right = x + image.width;
    const int bottom = y + image.height;
    const LabelTexCoord top_left = LabelTextureCoord(LabelScreenCorner::TopLeft);
    const LabelTexCoord top_right = LabelTextureCoord(LabelScreenCorner::TopRight);
    const LabelTexCoord bottom_right = LabelTextureCoord(LabelScreenCorner::BottomRight);
    const LabelTexCoord bottom_left = LabelTextureCoord(LabelScreenCorner::BottomLeft);
    const wxColour white(255, 255, 255);
    std::vector<GlesVertex> vertices;
    auto put = [&](int px, int py, LabelTexCoord uv) {
        vertices.push_back(MakeVertex(static_cast<float>(px), static_cast<float>(py), white, 1.f, uv.s, uv.t));
    };
    // Dois triângulos, a mesma ordem do GL_QUADS do desktop: topo-esquerdo,
    // topo-direito, base-direita, base-esquerda. t = 0 é a primeira linha
    // do wxImage, o topo da caixinha.
    put(x, y, top_left);
    put(right, y, top_right);
    put(right, bottom, bottom_right);
    put(x, y, top_left);
    put(right, bottom, bottom_right);
    put(x, bottom, bottom_left);
    DrawGlesVertices(vertices, true);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);
    glDeleteTextures(1, &texture);
}

class GlesRestore {
public:
    explicit GlesRestore(int width, int height) : m_ready(false) {
        m_program = GlesProgram();
        if (m_program == 0) {
            return;
        }
        glGetIntegerv(GL_CURRENT_PROGRAM, &m_previous_program);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &m_previous_buffer);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &m_previous_texture);
        m_blend = glIsEnabled(GL_BLEND);
        m_depth = glIsEnabled(GL_DEPTH_TEST);
        m_cull = glIsEnabled(GL_CULL_FACE);
        glGetIntegerv(GL_BLEND_SRC_RGB, &m_blend_src);
        glGetIntegerv(GL_BLEND_DST_RGB, &m_blend_dst);
        for (int index = 0; index < 3; ++index) {
            GLint enabled = 0;
            glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
            m_attrib[index] = enabled;
        }
        glUseProgram(m_program);
        float projection[16];
        OrthoScreen(projection, static_cast<float>(width), static_cast<float>(height));
        const GLint projection_location = glGetUniformLocation(m_program, "u_projection");
        if (projection_location >= 0) {
            glUniformMatrix4fv(projection_location, 1, GL_FALSE, projection);
        }
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        m_ready = true;
    }

    ~GlesRestore() {
        if (!m_ready) {
            return;
        }
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(m_previous_buffer));
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(m_previous_texture));
        for (int index = 0; index < 3; ++index) {
            if (m_attrib[index]) {
                glEnableVertexAttribArray(static_cast<GLuint>(index));
            } else {
                glDisableVertexAttribArray(static_cast<GLuint>(index));
            }
        }
        if (m_blend) {
            glEnable(GL_BLEND);
        } else {
            glDisable(GL_BLEND);
        }
        glBlendFunc(static_cast<GLenum>(m_blend_src), static_cast<GLenum>(m_blend_dst));
        if (m_depth) {
            glEnable(GL_DEPTH_TEST);
        } else {
            glDisable(GL_DEPTH_TEST);
        }
        if (m_cull) {
            glEnable(GL_CULL_FACE);
        } else {
            glDisable(GL_CULL_FACE);
        }
        glUseProgram(static_cast<GLuint>(m_previous_program));
    }

    bool ready() const { return m_ready; }

private:
    bool m_ready = false;
    GLuint m_program = 0;
    GLint m_previous_program = 0;
    GLint m_previous_buffer = 0;
    GLint m_previous_texture = 0;
    GLint m_blend_src = GL_ONE;
    GLint m_blend_dst = GL_ZERO;
    GLboolean m_blend = GL_FALSE;
    GLboolean m_depth = GL_FALSE;
    GLboolean m_cull = GL_FALSE;
    GLint m_attrib[3] = {0, 0, 0};
};

#endif  // LOP_GLES2

wxSize LabelSize(const wxString& text, const wxFont& font, const Palette& colors, double scale) {
    const LabelBitmap image = RasterizeLabel(text, font, colors, scale);
    return wxSize(image.width, image.height);
}

}  // namespace

void DrawOverrideDC(wxDC& dc, int width, int height, int thickness, ChartScheme scheme, const wxFont& font,
                    const wxString& label, double scale) {
    const wxColour frame = Colour(BorderColoursFor(scheme).frame);
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(frame));
    for (const PxBox& box : BorderBoxes(width, height, thickness)) {
        if (box.w > 0 && box.h > 0) {
            dc.DrawRectangle(box.x, box.y, box.w, box.h);
        }
    }
    if (label.empty()) {
        return;
    }
    const Palette colors = LabelPalette(scheme);
    dc.SetFont(font);
    wxCoord text_w = 0;
    wxCoord text_h = 0;
    dc.GetTextExtent(label, &text_w, &text_h);
    const int pad = ScaledPx(3, scale);
    const PxBox box = LabelBox(width, thickness, text_w + pad * 2, text_h + pad * 2);
    dc.SetPen(wxPen(frame));
    dc.SetBrush(wxBrush(colors.label_bg));
    dc.DrawRoundedRectangle(box.x, box.y, box.w, box.h, ScaledPx(3, scale));
    dc.SetTextForeground(colors.text);
    dc.SetBackgroundMode(wxTRANSPARENT);
    dc.DrawText(label, box.x + pad, box.y + pad);
}

void DrawOverrideGL(int width, int height, int thickness, ChartScheme scheme, const wxFont& font,
                    const wxString& label, double scale) {
    const wxColour frame = Colour(BorderColoursFor(scheme).frame);
    const Palette colors = LabelPalette(scheme);
    const wxSize size = label.empty() ? wxSize() : LabelSize(label, font, colors, scale);
    const PxBox label_box = LabelBox(width, thickness, size.GetWidth(), size.GetHeight());
#if !defined(LOP_GLES2)
    GlRestore restore(width, height);
    glColor4ub(frame.Red(), frame.Green(), frame.Blue(), 255);
    glBegin(GL_QUADS);
    for (const PxBox& box : BorderBoxes(width, height, thickness)) {
        glVertex2i(box.x, box.y);
        glVertex2i(box.x + box.w, box.y);
        glVertex2i(box.x + box.w, box.y + box.h);
        glVertex2i(box.x, box.y + box.h);
    }
    glEnd();
    if (!label.empty()) {
        DrawGlLabel(label, label_box.x, label_box.y, font, colors, scale);
    }
#else
    GlesRestore restore(width, height);
    if (!restore.ready()) {
        return;
    }
    std::vector<GlesVertex> vertices;
    for (const PxBox& box : BorderBoxes(width, height, thickness)) {
        PushRect(vertices, box, frame);
    }
    DrawGlesVertices(vertices, false);
    if (!label.empty()) {
        DrawGlesLabel(label, label_box.x, label_box.y, font, colors, scale);
    }
#endif
}

namespace {

wxColour LopColour(ChartScheme scheme) {
    switch (scheme) {
        case ChartScheme::Night:
            return wxColour(110, 0, 110);
        case ChartScheme::Dusk:
            return wxColour(140, 0, 140);
        case ChartScheme::Day:
        default:
            return wxColour(176, 0, 176);
    }
}

// Sizes in pixels for a scale (1 on desktop, larger on a phone).
struct LopSizes {
    double half_line;
    double mark;
    double ring_in;
    double ring_out;
    double dot;
};

LopSizes LopSizesFor(double scale) {
    const double s = SafeScale(scale);
    return {std::max(1.0, 1.0 * s), 3.0 * s, 7.0 * s, 9.0 * s, 2.5 * s};
}

// A point far off the canvas (a line projected past the chart edge) is
// left out rather than drawn with a huge coordinate.
bool Usable(const LopPx& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::fabs(p.x) < 1e6 && std::fabs(p.y) < 1e6;
}

// Triangles (three points each) for every shape, shared by the GL paths:
// GLES has no wide lines, so a line is a thin quad, a dot a fan.
void PushTriangle(std::vector<LopPx>& out, LopPx a, LopPx b, LopPx c) { out.insert(out.end(), {a, b, c}); }

void PushSegment(std::vector<LopPx>& out, LopPx p, LopPx q, double half) {
    const double dx = q.x - p.x;
    const double dy = q.y - p.y;
    const double len = std::hypot(dx, dy);
    if (len < 1e-6) {
        return;
    }
    const double nx = -dy / len * half;
    const double ny = dx / len * half;
    const LopPx a{p.x + nx, p.y + ny};
    const LopPx b{q.x + nx, q.y + ny};
    const LopPx c{q.x - nx, q.y - ny};
    const LopPx d{p.x - nx, p.y - ny};
    PushTriangle(out, a, b, c);
    PushTriangle(out, a, c, d);
}

void PushRing(std::vector<LopPx>& out, LopPx c, double r_in, double r_out) {
    constexpr int kSteps = 32;
    for (int i = 0; i < kSteps; ++i) {
        const double t0 = 2.0 * 3.14159265358979323846 * i / kSteps;
        const double t1 = 2.0 * 3.14159265358979323846 * (i + 1) / kSteps;
        const LopPx a{c.x + r_out * std::cos(t0), c.y + r_out * std::sin(t0)};
        const LopPx b{c.x + r_out * std::cos(t1), c.y + r_out * std::sin(t1)};
        const LopPx d{c.x + r_in * std::cos(t0), c.y + r_in * std::sin(t0)};
        const LopPx e{c.x + r_in * std::cos(t1), c.y + r_in * std::sin(t1)};
        if (r_in <= 0) {
            PushTriangle(out, c, a, b);
        } else {
            PushTriangle(out, a, b, e);
            PushTriangle(out, a, e, d);
        }
    }
}

std::vector<LopPx> LopTriangles(const LopOverlay& overlay, double scale) {
    const LopSizes sizes = LopSizesFor(scale);
    std::vector<LopPx> out;
    for (const std::vector<LopPx>& line : overlay.lines) {
        for (size_t i = 1; i < line.size(); ++i) {
            if (Usable(line[i - 1]) && Usable(line[i])) {
                PushSegment(out, line[i - 1], line[i], sizes.half_line);
            }
        }
    }
    for (const LopPx& mark : overlay.marks) {
        if (Usable(mark)) {
            PushRing(out, mark, 0, sizes.mark);
        }
    }
    if (overlay.has_triangle) {
        for (int i = 0; i < 3; ++i) {
            const LopPx& a = overlay.triangle[i];
            const LopPx& b = overlay.triangle[(i + 1) % 3];
            if (Usable(a) && Usable(b)) {
                PushSegment(out, a, b, 1.5 * sizes.half_line);
            }
        }
        for (const LopPx& v : overlay.triangle) {
            if (Usable(v)) {
                PushRing(out, v, 0, sizes.dot);
            }
        }
    }
    if (overlay.has_fix && Usable(overlay.fix)) {
        PushRing(out, overlay.fix, sizes.ring_in, sizes.ring_out);
        PushRing(out, overlay.fix, 0, sizes.dot);
    }
    return out;
}

}  // namespace

void DrawLopsDC(wxDC& dc, const LopOverlay& overlay, ChartScheme scheme, double scale) {
    const LopSizes sizes = LopSizesFor(scale);
    const wxColour colour = LopColour(scheme);
    const int width = std::max(1, static_cast<int>(std::lround(2 * sizes.half_line)));
    dc.SetPen(wxPen(colour, width));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    auto px = [](const LopPx& p) { return wxPoint(static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y))); };
    for (const std::vector<LopPx>& line : overlay.lines) {
        for (size_t i = 1; i < line.size(); ++i) {
            if (Usable(line[i - 1]) && Usable(line[i])) {
                dc.DrawLine(px(line[i - 1]), px(line[i]));
            }
        }
    }
    if (overlay.has_triangle) {
        dc.SetPen(wxPen(colour, std::max(1, static_cast<int>(std::lround(3.0 * sizes.half_line)))));
        for (int i = 0; i < 3; ++i) {
            const LopPx& a = overlay.triangle[i];
            const LopPx& b = overlay.triangle[(i + 1) % 3];
            if (Usable(a) && Usable(b)) {
                dc.DrawLine(px(a), px(b));
            }
        }
    }
    if (overlay.has_fix && Usable(overlay.fix)) {
        dc.SetPen(wxPen(colour, std::max(1, static_cast<int>(std::lround(sizes.ring_out - sizes.ring_in)))));
        dc.DrawCircle(px(overlay.fix), static_cast<int>(std::lround((sizes.ring_in + sizes.ring_out) / 2)));
    }
    dc.SetPen(wxPen(colour, 1));
    dc.SetBrush(wxBrush(colour));
    if (overlay.has_triangle) {
        for (const LopPx& v : overlay.triangle) {
            if (Usable(v)) {
                dc.DrawCircle(px(v), static_cast<int>(std::lround(sizes.dot)));
            }
        }
    }
    for (const LopPx& mark : overlay.marks) {
        if (Usable(mark)) {
            dc.DrawCircle(px(mark), static_cast<int>(std::lround(sizes.mark)));
        }
    }
    if (overlay.has_fix && Usable(overlay.fix)) {
        dc.DrawCircle(px(overlay.fix), static_cast<int>(std::lround(sizes.dot)));
    }
}

void DrawLopsGL(int width, int height, const LopOverlay& overlay, ChartScheme scheme, double scale) {
    const std::vector<LopPx> triangles = LopTriangles(overlay, scale);
    if (triangles.empty()) {
        return;
    }
    const wxColour colour = LopColour(scheme);
#if !defined(LOP_GLES2)
    GlRestore restore(width, height);
    glColor4ub(colour.Red(), colour.Green(), colour.Blue(), 255);
    glBegin(GL_TRIANGLES);
    for (const LopPx& p : triangles) {
        glVertex2d(p.x, p.y);
    }
    glEnd();
#else
    GlesRestore restore(width, height);
    if (!restore.ready()) {
        return;
    }
    std::vector<GlesVertex> vertices;
    vertices.reserve(triangles.size());
    for (const LopPx& p : triangles) {
        vertices.push_back(MakeVertex(static_cast<float>(p.x), static_cast<float>(p.y), colour, 1.f, 0.f, 0.f));
    }
    DrawGlesVertices(vertices, false);
#endif
}

}  // namespace lop
