/*
 * Copyright 2019-2022 University of Toronto
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * Authors: Mario Badr, Sameh Attia, Tanner Young-Schultz and Vaughn Betz
 */

#ifndef EZGL_CANVAS_HPP
#define EZGL_CANVAS_HPP

#include "ezgl/camera.hpp"
#include "ezgl/rectangle.hpp"
#include "ezgl/graphics.hpp"
#include "ezgl/color.hpp"
#include "ezgl/qt/qtutils.hpp"
#include "ezgl/qt/render_backend.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace ezgl {

/**** Functions in this class are for ezgl internal use; application code doesn't need to call them ****/

/**
 * Responsible for creating, destroying, and maintaining the rendering context of a QWidget.
 *
 * The backing widget is selected at runtime via @ref render_backend (one of immediate / deferred / rhi); the canvas
 * connects to the widget's resize and paint events to remain responsive.
 *
 * Each canvas is double-buffered. A full redraw runs the persistent draw callback
 * followed by the optional immediate draw callback. @see draw_canvas_persistent_fn and
 * draw_canvas_immediate_fn defined in render_backend.hpp for why we may need two callbacks.
 */
class canvas {
public:
  /**
   * Destructor.
   */
  ~canvas() = default;

  /**
   * Get the name (identifier) of the canvas.
   */
  char const *id() const
  {
    return m_canvas_id.c_str();
  }

  /**
   * Get the width of the canvas in pixels.
   */
  int width() const;

  /**
   * Get the height of the canvas in pixels.
   */
  int height() const;

  /**
   * Force the canvas to redraw itself.
   *
   * This will invoke both draw callbacks and queue a redraw of the QWidget.
   */
  void redraw();

  /**
   * @brief Perform a camera-only redraw when cached geometry is reusable. Meaningful on the RHI path only.
   *
   * @param reason Reason that triggers this view change (e.g. pan, zoom_in).
   * 
   * On the RHI path, the RHI backend checks whether the existing scene buffer can be reused.
   * If reuse is allowed, the backend updates the camera transform, runs the immediate draw callback,
   * and replays the persistent overlay commands. RHI composites both overlays in the same order as on a full redraw.
   * Otherwise, or on non-RHI paths, this falls back to a full redraw.
   */
  void redraw_at_view_change(view_change_reason reason);

  /**
   * Get an immutable reference to this canvas' camera.
   */
  camera const &get_camera() const
  {
    return m_camera;
  }

  /**
   * Get a mutable reference to this canvas' camera.
   */
  camera &get_camera()
  {
    return m_camera;
  }

  /**
   * Set the rendering backend type. Must be called before application::build_ui() or the first application::run().
   */
  void set_renderer_type(renderer_type t)
  {
    m_renderer_type = t;
  }

  /**
   * Set the callback which decides before a camera-only redraw if the cached geometry can be reused. Only meaningful on the RHI path.
   * If this setter is not called, redraw_at_view_change() will always perform a camera-only redraw.
   */
  void set_decide_reuse_geometry_callback(decide_reuse_geometry_fn cbk);

  /**
   * @brief Set the optional immediate draw callback for view-dependent content.
   *
   * Set this before building the UI or rendering offscreen. The backend copies
   * the callback when it is created.
   * Unlike the persistent callback, the immediate one is rerun at every frame and its content never goes into the GPU buffers on RHI.
   * Therefore, the best drawing calls to put here are small scene changes that would otherwise force a rebuild of the GPU buffers and persistent overlay,
   * especially if they occur frequently and cause a slow rendering speed.
   * 
   * @see draw_canvas_immediate_fn for more details
   */
  void set_draw_immediate_callback(draw_canvas_immediate_fn cbk);

  /**
   * Get the currently selected rendering backend type.
   *
   * @return The active renderer_type.
   *
   * @see ezgl::renderer_type for the available backend types.
   */
  renderer_type get_renderer_type() const
  {
    return m_renderer_type;
  }

  /**
   * Register a callback invoked after each canvas::redraw() completes.
   * Receives the total CPU time of the redraw in milliseconds — for RHI this
   * includes both command recording and flush(); for QPainter backends it
   * covers the execution of the full redraw.
   */
  void set_frame_timing_callback(std::function<void(double /*ms*/)> fn)
  {
    m_frame_timing_fn = std::move(fn);
  }

  /**
   * Create an animation renderer that can be used to draw on top of the current canvas
   */
  renderer *create_animation_renderer();

  /**
   * print_pdf, print_svg, and print_png generate a PDF, SVG, or PNG output file showing
   * all the graphical content of the current canvas.
   *
   * @param file_name   name of the output file
   * @return            returns true if the function has successfully generated the output file, otherwise
   *                    failed due to errors such as out of memory occurs.
   */
  bool print_pdf(const char *file_name, int width = 0, int height = 0);
  bool print_svg(const char *file_name, int width = 0, int height = 0);
  bool print_png(const char *file_name, int width = 0, int height = 0);

  /**
   * Run both draw callbacks on an offscreen surface of the given size without
   * saving any file. Use this to measure pure render time, separate from
   * PNG/PDF encoding overhead.
   */
  void draw_offscreen(int width, int height);

protected:
  // Only the ezgl::application can create and initialize a canvas object.
  friend class application;

  /**
   * Create a canvas that can be drawn to.
   */
  canvas(std::string canvas_id,
        draw_canvas_persistent_fn draw_persistent_callback,
        rectangle coordinate_system,
        color background_color);

  /**
   * Lazy initialization of the canvas class.
   *
   * This function is required because the GUI is not built until ezgl::application::run() loads the .ui file (UI
   * loading is deferred from the constructor to run() so Qt resources are registered). Canvas construction happens
   * before that via add_canvas(), so the backing widget is bound here at run time, before exec() starts the event
   * loop.
   */
  void initialize(QWidget *drawing_area);

private:
  // Name of the canvas in XML.
  std::string m_canvas_id;

  // Draws the main scene on full redraws.
  draw_canvas_persistent_fn m_draw_persistent_callback = [](renderer*) noexcept {};

  // Draws view-dependent content on full redraws and RHI camera-only redraws.
  draw_canvas_immediate_fn m_draw_immediate_callback = [](renderer*) noexcept {};

  // A callback used before a camera-only redraw to determine if the cached geometry can be reused.
  // Only used on the RHI path. If not explicitly set, it will always return true.
  decide_reuse_geometry_fn m_decide_reuse_geometry_callback = [](view_change_reason, renderer*) noexcept {return true;};
  // The transformations between the GUI and the world.
  camera m_camera;

  // The background color of the drawing area
  color m_background_color;

  // A non-owning pointer to the drawing area inside a window.
  QWidget *m_drawing_area = nullptr;

  // Requested backend type — set before run(), used by initialize() to pick the backend.
  renderer_type m_renderer_type = renderer_type::rhi;

  // Optional callback invoked after redraw() with the measured redraw CPU time in milliseconds.
  std::function<void(double)> m_frame_timing_fn = nullptr;

  // Active rendering backend — selected at initialize() time based on widget type.
  std::unique_ptr<render_backend> m_backend;

  // Renders the canvas into an off-screen QImage; shared by print_pdf/print_svg/print_png.
  QImage render_to_image(int surface_width, int surface_height);

  /// Suspend redrawing on the active backend; no-op if no backend is active.
  /// @see render_backend::suspend_redraw
  void suspend_redraw();

  /// Resume redrawing on the active backend, flushing any pending redraw; no-op
  /// if no backend is active. @see render_backend::suspend_redraw
  void resume_redraw();
};
}

#endif //EZGL_CANVAS_HPP
