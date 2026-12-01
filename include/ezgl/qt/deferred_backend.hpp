#pragma once

#include "ezgl/qt/render_backend.hpp"
#include "ezgl/qt/deferred_renderer.hpp"
#include "ezgl/camera.hpp"
#include "ezgl/color.hpp"

#include <QImage>
#include <QWidget>

namespace ezgl {

class Painter;

/**
 * QPainter-backed rendering backend (deferred_renderer path).
 *
 * Owns the off-screen QImage surface and Painter, recreating them on every
 * resize.  Geometry is re-submitted through deferred_renderer on each frame.
 */
class deferred_backend final : public render_backend {
public:
    /**
     * @param drawing_area     Qt widget to render into (a DrawingAreaWidget,
     *                         which supplies the off-screen surface).
     * @param draw_persistent_callback    Application scene-drawing callback, invoked each
     *                         redraw.
     * @param draw_immediate_callback Application draw callback invoked after the persistent callback.
     * @param cam              Camera supplying the view and world→screen
     *                         transform.
     * @param background_color Color the surface is cleared to before each frame.
     */
    deferred_backend(QWidget*       drawing_area,
                     draw_canvas_persistent_fn draw_persistent_callback,
                     draw_canvas_immediate_fn  draw_immediate_callback,
                     camera*                  cam,
                     color                    background_color);

    /// Destroys the owned Painter and renderers. The surface is
    /// owned by the DrawingAreaWidget, so it is not freed here.
    ~deferred_backend() override;

    /// Clears the surface to the background color, records both draw callbacks
    /// through the same deferred_renderer, then flushes and requests a widget
    /// repaint. The renderer is reused across redraws.
    /// @see render_backend::redraw
    void redraw() override;

    /// No scene cache exists on this path, so this falls through to a full
    /// @ref redraw. @see render_backend::redraw_at_view_change
    void redraw_at_view_change(view_change_reason /*reason*/) override;

    /// Recreates the off-screen surface and Painter at the new size, redraws,
    /// and rebinds the animation renderer's painter. @see render_backend::on_resize
    void on_resize(int w, int h) override;

    /// Lazily creates an immediate_renderer (sharing this backend's Painter and
    /// camera) for animation overlays, reusing it on later calls.
    /// @see render_backend::create_animation_renderer
    renderer* create_animation_renderer() override;

    /// Renders a fresh frame at (w, h) into a new QImage via an independent
    /// Painter and deferred_renderer. @see render_backend::render_to_image
    QImage render_to_image(int w, int h) override;

private:
    /// Pulls a fresh off-screen surface from the DrawingAreaWidget and rebuilds
    /// the Painter. Called on construction and on every resize.
    void recreate_surface();

    QWidget*                           m_drawing_area;                   ///< Target Qt widget (not owned); the DrawingAreaWidget supplying the surface.
    draw_canvas_persistent_fn          m_draw_persistent_callback;       ///< Application scene-drawing callback, invoked each redraw.
    draw_canvas_immediate_fn           m_draw_immediate_callback;        ///< Records immediate content after the main scene, invoked after the persistent callback.
    camera*                            m_camera;                         ///< Camera providing the view and world→screen transform (not owned).
    color                              m_background_color;               ///< Color the surface is cleared to before each frame.

    QImage*                            m_surface = nullptr;              ///< Off-screen render target; owned by the DrawingAreaWidget, not freed here.
    Painter*                           m_painter = nullptr;              ///< Painter wrapping m_surface; owned, recreated on resize, deleted in dtor.
    std::unique_ptr<deferred_renderer> m_renderer = nullptr;             ///< Deferred renderer; owned, recreated on resize.
    renderer*                          m_animation_renderer = nullptr;   ///< Lazily created overlay renderer; owned, deleted in dtor.
};

} // namespace ezgl
