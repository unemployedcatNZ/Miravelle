#pragma once

namespace mv {

// An offscreen image the Renderer can draw a scene into (set RenderView::framebuffer to Framebuffer()),
// which the Canvas can then show (Canvas::Image with Texture()). Used for the character portrait.
class RenderTarget {
public:
    RenderTarget() = default;
    ~RenderTarget();
    RenderTarget(const RenderTarget&) = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    // Makes (or remakes) the image at this size; does nothing if it's already that size.
    void Resize(int width, int height);

    unsigned Framebuffer() const { return m_framebuffer; }
    unsigned Texture() const { return m_texture; }
    int Width() const { return m_width; }
    int Height() const { return m_height; }

private:
    void Release();

    unsigned m_framebuffer = 0;
    unsigned m_texture = 0;
    unsigned m_depth = 0;
    int m_width = 0;
    int m_height = 0;
};

} // namespace mv
