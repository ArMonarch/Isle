#include <SharedDefs.hpp>
#include <any>
#include <cairo.h>
#include <climits>
#include <cmath>
#include <config/shared/actions/ConfigActions.hpp>
#include <cstdint>
#include <cstring>
#include <desktop/DesktopTypes.hpp>
#include <desktop/state/FocusState.hpp>
#include <desktop/state/ViewState.hpp>
#include <desktop/state/WindowState.hpp>
#include <desktop/view/window/Window.hpp>
#include <desktop/view/window/WindowMetadata.hpp>
#include <desktop/view/window/WindowPresentation.hpp>
#include <devices/IPointer.hpp>
#include <event/EventBus.hpp>
#include <hyprgraphics/image/Image.hpp>
#include <hyprutils/math/Box.hpp>
#include <hyprutils/memory/SharedPtr.hpp>
#include <hyprutils/memory/UniquePtr.hpp>
#include <hyprutils/signal/Listener.hpp>
#include <layout/LayoutManager.hpp>
#include <layout/supplementary/DragController.hpp>
#include <linux/input-event-codes.h>
#include <managers/fullscreen/FullscreenController.hpp>
#include <managers/fullscreen/FullscreenTypes.hpp>
#include <managers/input/InputManager.hpp>
#include <output/Monitor.hpp>
#include <plugins/PluginAPI.hpp>
#include <render/Renderer.hpp>
#include <render/decorations/DecorationPositioner.hpp>
#include <render/decorations/IHyprWindowDecoration.hpp>
#include <render/pass/RectPassElement.hpp>
#include <render/pass/TexPassElement.hpp>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <wayland-server-protocol.h>

#include "app_icon.hpp"
#include "icons.hpp"
#include "theme.hpp"

enum IsleWindowFlag : uint32_t {
  IsleWindowFlag_Floating = 1 << 0,
  IsleWindowFlag_Active = 1 << 1,
};

enum IsleTitleBarSlot : uint32_t {
  IsleTitleBarSlot_Minimize = 0,
  IsleTitleBarSlot_Maximize = 1,
  IsleTitleBarSlot_Close = 2,
  IsleTitleBarSlot_Count = 3,
};

struct IsleBox {
  float x;
  float y;
  float width;
  float height;
};

inline HANDLE PHANDLE = nullptr;

static inline const uint32_t CORNER_RADIUS = 3;
static inline const uint32_t HEIGHT = 24;
static inline const uint32_t GAP = 3;
static inline const uint32_t ICON_SIZE = 16;
static inline const uint32_t ICON_TEXTURE_PIXEL_SIZE = 32;
static inline const uint32_t APP_ICON_CACHE_SIZE = 32;
static inline const uint32_t APP_ICON_WINDOW_CLASS_CAPACITY = 256;
static inline const uint32_t BUTTON_SIZE = 32;
static inline const uint32_t TITLE_FONT_SIZE = 12;
static inline const uint32_t TITLE_PADDING = 8;
static inline const uint32_t TITLE_MIN_WIDTH = 32;
static inline const uint32_t DOUBLE_CLICK_DELAY_MS = 400;
static inline const int TITLE_FULL_TEXTURE_MAX_PIXEL_WIDTH = 4096;
static inline const float INACTIVE_ICON_ALPHA = 0.5f;
static inline const float HOVERED_SLOT_HIGHLIGHT_ALPHA = 0.10f;
static inline const float PRESSED_SLOT_HIGHLIGHT_ALPHA = 0.18f;
static inline const float HOVERED_CLOSE_SLOT_HIGHLIGHT_ALPHA = 1.0f;
static inline const float PRESSED_CLOSE_SLOT_HIGHLIGHT_ALPHA = 0.85f;
static inline const char *MINIMIZED_WORKSPACE_NAME = "special:minimized";
static inline const char *MINIMIZED_ORIGIN_TAG_PREFIX = "isle-minimized-from:";
static inline const uint32_t MINIMIZED_ORIGIN_TAG_REMOVAL_LIMIT = 8;
static inline const char *NO_DECORATIONS_TAG = "no-isle-decorations";

static ThemePalette isle_theme_palette;

APICALL EXPORT std::string PLUGIN_API_VERSION() { return HYPRLAND_API_VERSION; }

static SDecorationPositioningInfo request_isle_title_bar_decoration_info(uint32_t flag) {
  SDecorationPositioningInfo info;
  info.policy = DECORATION_POSITION_STICKY;
  info.edges = DECORATION_EDGE_TOP;
  info.priority = 10;
  info.desiredExtents = {
      .topLeft = {0.0, (double)((flag & IsleWindowFlag_Floating) ? HEIGHT + GAP : 0)}, .bottomRight = {0, 0}
  };
  info.reserved = true;
  return info;
}

static IsleBox compute_isle_title_bar_slot_box(IsleTitleBarSlot slot, float bar_width) {
  IsleBox box = {};
  box.y = 0;
  box.height = HEIGHT;
  switch (slot) {
  case IsleTitleBarSlot_Minimize:
    box.x = bar_width - 3 * BUTTON_SIZE;
    box.width = BUTTON_SIZE;
    break;
  case IsleTitleBarSlot_Maximize:
    box.x = bar_width - 2 * BUTTON_SIZE;
    box.width = BUTTON_SIZE;
    break;
  case IsleTitleBarSlot_Close:
    box.x = bar_width - BUTTON_SIZE;
    box.width = BUTTON_SIZE;
    break;
  case IsleTitleBarSlot_Count:
    box.height = 0;
    break;
  }
  return box;
}

static bool isle_title_bar_has_room_for_slots(float bar_width) {
  return bar_width >= IsleTitleBarSlot_Count * BUTTON_SIZE;
}

static bool window_exists_and_is_floating_and_is_not_tagged_to_hide_isle_title_bar(const PHLWINDOW &w) {
  if (w && w->isFloating() && !(w->m_ruleApplicator->m_tagKeeper.isTagged(NO_DECORATIONS_TAG)))
    return true;
  return false;
}

static IsleBox compute_isle_title_bar_app_icon_box() {
  IsleBox box = {};
  box.x = TITLE_PADDING;
  box.y = (HEIGHT - ICON_SIZE) / 2.0f;
  box.width = ICON_SIZE;
  box.height = ICON_SIZE;
  return box;
}

static bool isle_title_bar_has_room_for_app_icon(float bar_width) {
  return bar_width >= IsleTitleBarSlot_Count * BUTTON_SIZE + 2 * TITLE_PADDING + ICON_SIZE;
}

static IsleBox compute_isle_title_bar_title_box(float bar_width, bool app_icon_shown) {
  const float app_icon_offset = app_icon_shown ? ICON_SIZE + TITLE_PADDING : 0;
  IsleBox box = {};
  box.x = TITLE_PADDING + app_icon_offset;
  box.y = 0;
  box.width = bar_width - IsleTitleBarSlot_Count * BUTTON_SIZE - 2 * TITLE_PADDING - app_icon_offset;
  box.height = HEIGHT;
  return box;
}

static bool isle_title_bar_has_room_for_title(float bar_width, bool app_icon_shown) {
  return compute_isle_title_bar_title_box(bar_width, app_icon_shown).width >= TITLE_MIN_WIDTH;
}

static IsleTitleBarSlot find_isle_title_bar_slot_at_bar_x(float bar_x, float bar_width) {
  if (!isle_title_bar_has_room_for_slots(bar_width))
    return IsleTitleBarSlot_Count;
  for (uint32_t slot = 0; slot < IsleTitleBarSlot_Count; slot++) {
    IsleBox slot_box = compute_isle_title_bar_slot_box((IsleTitleBarSlot)slot, bar_width);
    if (bar_x >= slot_box.x && bar_x < slot_box.x + slot_box.width)
      return (IsleTitleBarSlot)slot;
  }
  return IsleTitleBarSlot_Count;
}

static void remove_every_isle_minimized_origin_tag_from_window(const PHLWINDOW &w) {
  for (uint32_t removal = 0; removal < MINIMIZED_ORIGIN_TAG_REMOVAL_LIMIT; removal++) {
    std::string origin_tag;
    for (const auto &tag : w->m_ruleApplicator->m_tagKeeper.getTags()) {
      if (tag.starts_with(MINIMIZED_ORIGIN_TAG_PREFIX)) {
        origin_tag = tag;
        break;
      }
    }
    if (origin_tag.empty())
      return;
    (void)Config::Actions::tag("-" + origin_tag, w);
  }
}

struct IsleWindowFill {
  bool filled;
  CBox saved_box;
  CBox filled_box;
  bool drag_restore_pending;
  Vector2D drag_restore_press_cursor;
};

static CBox get_window_goal_box(const PHLWINDOW &w) {
  return CBox(
      w->position(Desktop::View::IGeometric::GEOMETRIC_GOAL), w->size(Desktop::View::IGeometric::GEOMETRIC_GOAL)
  );
}

static void set_floating_window_box_floored_to_whole_pixels(const PHLWINDOW &w, const CBox &box) {
  g_layoutManager->setTargetGeom(CBox(box.pos().floor(), box.size().floor()), w->layoutTarget());
}

static void
run_isle_title_bar_slot_action_on_window_restoring_its_saved_box_before_maximizing_if_still_filled_or_its_filled_box_if_maximize_is_refused(
    IsleTitleBarSlot slot,
    IsleWindowFill *fill,
    const PHLWINDOW &w
) {
  switch (slot) {
  case IsleTitleBarSlot_Minimize: {
    if (!w->m_workspace)
      break;
    const std::string origin_workspace_address = w->m_workspace->addressableName();
    if (origin_workspace_address == MINIMIZED_WORKSPACE_NAME)
      break;
    (void)Config::Actions::moveToWorkspace(MINIMIZED_WORKSPACE_NAME, true, w);
    if (!w->m_workspace || w->m_workspace->addressableName() != MINIMIZED_WORKSPACE_NAME)
      break;
    remove_every_isle_minimized_origin_tag_from_window(w);
    (void)Config::Actions::tag(std::string("+") + MINIMIZED_ORIGIN_TAG_PREFIX + origin_workspace_address, w);
    break;
  }
  case IsleTitleBarSlot_Maximize: {
    const bool still_filled = !Fullscreen::controller()->isFullscreen(w, Fullscreen::FSMODE_MAXIMIZED) &&
                              fill->filled && get_window_goal_box(w) == fill->filled_box;
    if (still_filled)
      set_floating_window_box_floored_to_whole_pixels(w, fill->saved_box);
    (void)Config::Actions::fullscreenWindow(Fullscreen::FSMODE_MAXIMIZED, true, w);
    if (still_filled) {
      if (Fullscreen::controller()->isFullscreen(w, Fullscreen::FSMODE_MAXIMIZED))
        fill->filled = false;
      else
        set_floating_window_box_floored_to_whole_pixels(w, fill->filled_box);
    }
    break;
  }
  case IsleTitleBarSlot_Close:
    (void)Config::Actions::closeWindow(w);
    break;
  case IsleTitleBarSlot_Count:
    break;
  }
}

static void
fill_window_to_monitor_work_area_within_its_size_hints_keeping_its_bar_on_screen_saving_its_box_or_restore_saved_box_if_still_filled(
    IsleWindowFill *fill,
    const PHLWINDOW &w,
    const CBox &box_before_double_click
) {
  if (Fullscreen::controller()->isFullscreen(w))
    return;
  if (fill->filled && box_before_double_click == fill->filled_box) {
    set_floating_window_box_floored_to_whole_pixels(w, fill->saved_box);
    fill->filled = false;
    return;
  }
  const PHLMONITOR monitor = w->m_monitor.lock();
  if (!monitor)
    return;
  const CBox work_area = monitor->logicalBoxMinusReserved();
  const SBoxExtents reserved = w->getFullWindowReservedArea();
  const Vector2D fill_size = work_area.size() - reserved.topLeft - reserved.bottomRight;
  if (fill_size.x < MIN_WINDOW_SIZE || fill_size.y < MIN_WINDOW_SIZE)
    return;
  Vector2D size = fill_size;
  if (!w->backend().isX11()) {
    const Desktop::View::SGeometryHints hints =
        w->backend().geometryHints(Desktop::View::eBackendState::BACKEND_STATE_CURRENT);
    size = fill_size.clamp(
        hints.minSize.value_or(Vector2D{MIN_WINDOW_SIZE, MIN_WINDOW_SIZE}),
        hints.maxSize.value_or(Vector2D{INFINITY, INFINITY})
    );
  }
  set_floating_window_box_floored_to_whole_pixels(
      w, CBox(work_area.pos() + reserved.topLeft + ((fill_size - size) / 2.0).getComponentMax(Vector2D{0, 0}), size)
  );
  fill->filled = true;
  fill->saved_box = box_before_double_click;
  fill->filled_box = get_window_goal_box(w);
}

static void resize_window_to_saved_size_keeping_its_top_edge_and_the_cursor_on_its_title_area(
    const IsleWindowFill *fill,
    const PHLWINDOW &w,
    const CBox &box,
    const Vector2D &cursor
) {
  const Vector2D size = fill->saved_box.size();
  double cursor_offset_max = size.x;
  if (isle_title_bar_has_room_for_slots((float)size.x))
    cursor_offset_max = size.x - IsleTitleBarSlot_Count * BUTTON_SIZE - 1;
  const double cursor_offset = fmax(0.0, fmin(cursor_offset_max, (cursor.x - box.x) / box.w * size.x));
  set_floating_window_box_floored_to_whole_pixels(w, CBox(Vector2D{cursor.x - cursor_offset, box.y}, size));
}

static void
if_drag_restore_is_pending_resize_move_dragged_window_to_saved_size_and_continue_its_drag_once_threshold_is_reached_and_cursor_left_its_press_position_or_clear_pending_if_not_move_dragged_or_maximized(
    IsleWindowFill *fill,
    const PHLWINDOW &w
) {
  if (!fill->drag_restore_pending)
    return;
  const bool dragged = w && !Fullscreen::controller()->isFullscreen(w) &&
                       g_layoutManager->dragController()->target() == w->layoutTarget() &&
                       g_layoutManager->dragController()->mode() == MBIND_MOVE;
  const Vector2D cursor = g_pInputManager->getMouseCoordsInternal();
  if (dragged &&
      (!g_layoutManager->dragController()->dragThresholdReached() || cursor == fill->drag_restore_press_cursor))
    return;
  fill->drag_restore_pending = false;
  if (!dragged)
    return;
  resize_window_to_saved_size_keeping_its_top_edge_and_the_cursor_on_its_title_area(
      fill, w, get_window_goal_box(w), cursor
  );
  g_layoutManager->dragController()->updateDragWindow();
}

static SP<Render::ITexture>
create_isle_icon_texture_from_shape(const IsleIconShape *shape, int pixel_size, uint32_t argb) {
  if (!shape || pixel_size <= 0)
    return nullptr;

  cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pixel_size, pixel_size);
  if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(surface);
    return nullptr;
  }
  cairo_t *cairo = cairo_create(surface);

  cairo_save(cairo);
  cairo_set_operator(cairo, CAIRO_OPERATOR_CLEAR);
  cairo_paint(cairo);
  cairo_restore(cairo);

  cairo_scale(cairo, pixel_size / ICON_VIEWBOX_SIZE, pixel_size / ICON_VIEWBOX_SIZE);
  cairo_set_source_rgba(
      cairo, ((argb >> 16) & 0xFF) / 255.0, ((argb >> 8) & 0xFF) / 255.0, (argb & 0xFF) / 255.0,
      ((argb >> 24) & 0xFF) / 255.0
  );
  cairo_set_fill_rule(cairo, CAIRO_FILL_RULE_EVEN_ODD);

  uint32_t point_index = 0;
  for (uint32_t contour = 0; contour < shape->contour_count; contour++) {
    uint32_t contour_point_count = shape->contour_point_counts[contour];
    cairo_move_to(cairo, shape->points[2 * point_index], shape->points[2 * point_index + 1]);
    for (uint32_t i = 1; i < contour_point_count; i++)
      cairo_line_to(cairo, shape->points[2 * (point_index + i)], shape->points[2 * (point_index + i) + 1]);
    cairo_close_path(cairo);
    point_index += contour_point_count;
  }
  cairo_fill(cairo);

  cairo_surface_flush(surface);
  SP<Render::ITexture> texture = g_pHyprRenderer->createTexture(surface);

  cairo_destroy(cairo);
  cairo_surface_destroy(surface);
  return texture;
}

struct IsleTitleTexture {
  int font_pixel_size;
  uint32_t argb;
  int full_title_width;
  int truncated_title_width;
  SP<Render::ITexture> texture;
};

// get_or_render_isle_title_texture_full_or_truncated_to_max_pixel_width
static SP<Render::ITexture> get_or_render_isle_title_texture(
    IsleTitleTexture *title_texture,
    const std::string &title,
    int font_pixel_size,
    int title_box_max_width,
    uint32_t argb
) {
  if (!title_texture->texture || title_texture->font_pixel_size != font_pixel_size || title_texture->argb != argb) {
    title_texture->texture = g_pHyprRenderer->renderText(
        title, CHyprColor((uint64_t)argb), font_pixel_size, false, "", TITLE_FULL_TEXTURE_MAX_PIXEL_WIDTH, 600
    );
    if (!title_texture->texture)
      return nullptr;
    title_texture->font_pixel_size = font_pixel_size;
    title_texture->argb = argb;
    title_texture->full_title_width = (int)title_texture->texture->m_size.x;
    title_texture->truncated_title_width = 0;
  }

  const int truncated_title_width = title_texture->full_title_width <= title_box_max_width ? 0 : title_box_max_width;
  if (title_texture->truncated_title_width != truncated_title_width) {
    title_texture->texture = g_pHyprRenderer->renderText(
        title, CHyprColor((uint64_t)argb), font_pixel_size, false, "",
        truncated_title_width ? truncated_title_width : TITLE_FULL_TEXTURE_MAX_PIXEL_WIDTH, 600
    );
    title_texture->truncated_title_width = truncated_title_width;
  }
  return title_texture->texture;
}

static SP<Render::ITexture> isle_icon_textures[IsleIcon_Count];

static SP<Render::ITexture> get_or_create_isle_icon_texture(IsleIcon icon, uint32_t argb) {
  if (!isle_icon_textures[icon]) {
    isle_icon_textures[icon] =
        create_isle_icon_texture_from_shape(&isle_icon_shapes[icon], ICON_TEXTURE_PIXEL_SIZE, argb);
  }
  return isle_icon_textures[icon];
}

static void release_isle_icon_textures() {
  for (uint32_t icon = 0; icon < IsleIcon_Count; icon++)
    isle_icon_textures[icon] = {};
}

static const unsigned char isle_fallback_app_icon_png[] = {
#embed "nixos_logo_32.png"
};

struct IsleAppIcon {
  char window_class[APP_ICON_WINDOW_CLASS_CAPACITY];
  SP<Render::ITexture> texture;
  uint64_t last_use;
};

static SP<Render::ITexture> isle_fallback_app_icon_texture;
static IsleAppIcon isle_app_icons[APP_ICON_CACHE_SIZE];
static uint64_t isle_app_icon_use_count;

static SP<Render::ITexture>
create_isle_app_icon_texture_from_image_scaled_to_fit_and_centred(Hyprgraphics::CImage *image) {
  if (!image->success())
    return nullptr;

  const SP<Hyprgraphics::CCairoSurface> image_surface = image->cairoSurface();
  const Vector2D image_size = image_surface->size();

  cairo_surface_t *surface =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, ICON_TEXTURE_PIXEL_SIZE, ICON_TEXTURE_PIXEL_SIZE);
  cairo_t *cairo = cairo_create(surface);

  const double scale = ICON_TEXTURE_PIXEL_SIZE / fmax(image_size.x, image_size.y);
  cairo_translate(cairo, ICON_TEXTURE_PIXEL_SIZE / 2.0, ICON_TEXTURE_PIXEL_SIZE / 2.0);
  cairo_scale(cairo, scale, scale);
  cairo_set_source_surface(cairo, image_surface->cairo(), -image_size.x / 2.0, -image_size.y / 2.0);
  cairo_paint(cairo);

  cairo_surface_flush(surface);
  SP<Render::ITexture> texture = g_pHyprRenderer->createTexture(surface);

  cairo_destroy(cairo);
  cairo_surface_destroy(surface);
  return texture;
}

static void create_isle_fallback_app_icon_texture() {
  Hyprgraphics::CImage image(isle_fallback_app_icon_png, Hyprgraphics::IMAGE_FORMAT_PNG);
  isle_fallback_app_icon_texture = create_isle_app_icon_texture_from_image_scaled_to_fit_and_centred(&image);
}

static SP<Render::ITexture>
get_isle_app_icon_texture_for_window_class_or_load_it_or_the_fallback_into_the_least_recently_used_entry(
    const char *window_class
) {
  const size_t window_class_size = strlen(window_class) + 1;
  if (window_class_size > APP_ICON_WINDOW_CLASS_CAPACITY)
    return isle_fallback_app_icon_texture;

  isle_app_icon_use_count++;
  IsleAppIcon *app_icon = &isle_app_icons[0];
  for (uint32_t i = 0; i < APP_ICON_CACHE_SIZE; i++) {
    IsleAppIcon *candidate = &isle_app_icons[i];
    if (candidate->last_use && strcmp(candidate->window_class, window_class) == 0) {
      candidate->last_use = isle_app_icon_use_count;
      return candidate->texture;
    }
    if (candidate->last_use < app_icon->last_use)
      app_icon = candidate;
  }

  memcpy(app_icon->window_class, window_class, window_class_size);
  app_icon->last_use = isle_app_icon_use_count;
  app_icon->texture = nullptr;
  char path[PATH_MAX];
  if (app_icon_find_file_path_for_window_class(window_class, path, sizeof(path))) {
    Hyprgraphics::CImage image(path, {(double)ICON_TEXTURE_PIXEL_SIZE, (double)ICON_TEXTURE_PIXEL_SIZE});
    app_icon->texture = create_isle_app_icon_texture_from_image_scaled_to_fit_and_centred(&image);
  }
  if (!app_icon->texture)
    app_icon->texture = isle_fallback_app_icon_texture;
  return app_icon->texture;
}

static void release_isle_app_icon_textures_and_fallback() {
  for (uint32_t i = 0; i < APP_ICON_CACHE_SIZE; i++)
    isle_app_icons[i] = {};
  isle_fallback_app_icon_texture = nullptr;
}

static CHyprColor create_hyprland_color_from_argb_with_alpha_multiplied(uint32_t argb, float alpha_multiplier) {
  CHyprColor color = CHyprColor((uint64_t)argb);
  color.a *= alpha_multiplier;
  return color;
}

static void add_isle_hyprland_notification_with_text_and_icon(const char *text, eIcons icon) {
  const std::unordered_map<std::string, std::any> notification = {
      {"text", std::string(text)}, {"time", (uint64_t)5000}, {"color", CHyprColor(0)}, {"icon", icon}
  };
  HyprlandAPI::addNotificationV2(PHANDLE, notification);
}

struct IsleTitleBarInput {
  IsleTitleBarSlot pressed_slot;
  IsleTitleBarSlot hovered_slot;
  bool has_last_title_press;
  uint32_t last_title_press_time_ms;
  CBox last_title_press_box;
};

struct IsleTitleBarButtonEvent {
  IsleTitleBarSlot slot;
  uint32_t button;
  bool pressed;
  uint32_t time_ms;
};

class IsleTitleBarDecoration;
static void update_isle_title_bar_hovered_slot_and_disarm_pressed_slot_from_cursor(
    IsleTitleBarDecoration *decoration,
    const PHLWINDOW &w,
    const Vector2D &coords
);
static void
clear_title_press_record_on_press_then_arm_isle_title_bar_slot_on_left_press_or_clear_hover_and_run_its_action_on_left_release_over_it_or_disarm(
    IsleTitleBarDecoration *decoration,
    const PHLWINDOW &w,
    const IsleTitleBarButtonEvent *event
);
static void
disarm_isle_title_bar_slot_and_clear_title_press_record_on_press_then_on_left_press_fill_or_restore_window_on_double_click_or_focus_and_raise_window_and_record_press_and_drag_it_unless_maximized(
    IsleTitleBarDecoration *decoration,
    const PHLWINDOW &w,
    const IsleTitleBarButtonEvent *event
);

class IsleTitleBarDecoration : public IHyprWindowDecoration {
public:
  CBox assigned_geometry;
  IsleTitleBarInput input = {IsleTitleBarSlot_Count, IsleTitleBarSlot_Count, false, 0, CBox()};
  CHyprSignalListener mouse_move_listener;
  CHyprSignalListener title_change_listener;
  CHyprSignalListener class_change_listener;
  IsleTitleTexture title_texture = {};
  SP<Render::ITexture> app_icon_texture;
  bool app_icon_looked_up = false;
  IsleWindowFill fill = {};

  IsleTitleBarDecoration(PHLWINDOW w) : IHyprWindowDecoration(w) {
    mouse_move_listener = Event::bus()->m_events.input.mouse.move.listen([this](
                                                                             Vector2D coords, Event::SCallbackInfo &
                                                                         ) {
      const PHLWINDOW w = owningWindow();
      if_drag_restore_is_pending_resize_move_dragged_window_to_saved_size_and_continue_its_drag_once_threshold_is_reached_and_cursor_left_its_press_position_or_clear_pending_if_not_move_dragged_or_maximized(
          &fill, w
      );
      update_isle_title_bar_hovered_slot_and_disarm_pressed_slot_from_cursor(this, w, coords);
    });
    title_change_listener = Event::bus()->m_events.window.title.listen([this](const PHLWINDOW &changed_window) {
      if (changed_window != owningWindow())
        return;
      title_texture.texture = nullptr;
      damageEntire();
    });
    class_change_listener = Event::bus()->m_events.window.class_.listen([this](const PHLWINDOW &changed_window) {
      if (changed_window != owningWindow())
        return;
      app_icon_texture = nullptr;
      app_icon_looked_up = false;
      damageEntire();
    });
  }

  SDecorationPositioningInfo getPositioningInfo() override {
    uint32_t flag = {};
    const PHLWINDOW w = owningWindow();
    if (window_exists_and_is_floating_and_is_not_tagged_to_hide_isle_title_bar(w))
      flag |= IsleWindowFlag_Floating;
    return request_isle_title_bar_decoration_info(flag);
  }

  void onPositioningReply(const SDecorationPositioningReply &reply) override {
    assigned_geometry = reply.assignedGeometry;
  }

  void draw(
      Render::CRenderContext &ctx,
      PHLMONITOR monitor,
      float const &alpha,
      const Render::SWindowRenderPresentation &presentation
  ) override {
    // TODO-UPDATE-COMMENT: also returns early when the owning window is gone (null)
    // TODO-UPDATE-COMMENT: also returns early for floating windows tagged to hide the title bar
    // ---
    // return early: tiled windows don't get a title bar
    const PHLWINDOW w = owningWindow();
    if (!window_exists_and_is_floating_and_is_not_tagged_to_hide_isle_title_bar(w))
      return;

    CBox box = assigned_geometry;
    box.translate(g_pDecorationPositioner->getEdgeDefinedPoint(DECORATION_EDGE_TOP, w));
    box.translate(presentation.workspaceOffset);
    box.translate(presentation.floatingOffset - monitor->m_position);
    box.h = HEIGHT;

    const double scale = monitor->scale();
    const double bar_x = box.x;
    const double bar_y = box.y;
    const double bar_width = box.w;

    box.scale(scale).round();

    const bool active = Desktop::focusState()->isWindowActive(w);

    CRectPassElement::SRectData rect;
    rect.box = box;
    ThemePaletteSlot background_slot = active ? ThemePaletteSlot_Base01 : ThemePaletteSlot_Base00;
    rect.color = create_hyprland_color_from_argb_with_alpha_multiplied(isle_theme_palette.argb[background_slot], alpha);
    rect.round = (int)(CORNER_RADIUS * scale);
    rect.workspacePresentation = presentation;
    g_pHyprRenderer->addPassElement(ctx, makeUnique<CRectPassElement>(rect));

    if (!isle_title_bar_has_room_for_slots((float)bar_width))
      return;

    static const IsleIcon slot_icons[IsleTitleBarSlot_Count] = {
        IsleIcon_Minimize,
        IsleIcon_Maximize,
        IsleIcon_Close,
    };

    const bool maximized = Fullscreen::controller()->isFullscreen(w, Fullscreen::FSMODE_MAXIMIZED);
    const int icon_pixel_size = (int)std::round(ICON_SIZE * scale);
    const uint32_t icon_argb = isle_theme_palette.argb[ThemePaletteSlot_Base05];
    for (uint32_t slot = 0; slot < IsleTitleBarSlot_Count; slot++) {
      IsleIcon slot_icon = slot_icons[slot];
      if (slot == IsleTitleBarSlot_Maximize && maximized)
        slot_icon = IsleIcon_Restore;
      IsleBox slot_box = compute_isle_title_bar_slot_box((IsleTitleBarSlot)slot, (float)bar_width);

      if (slot == input.hovered_slot) {
        const bool pressed = slot == input.pressed_slot;
        ThemePaletteSlot highlight_palette_slot = ThemePaletteSlot_Base05;
        float highlight_alpha = pressed ? PRESSED_SLOT_HIGHLIGHT_ALPHA : HOVERED_SLOT_HIGHLIGHT_ALPHA;
        if (slot == IsleTitleBarSlot_Close) {
          highlight_palette_slot = ThemePaletteSlot_Base08;
          highlight_alpha = pressed ? PRESSED_CLOSE_SLOT_HIGHLIGHT_ALPHA : HOVERED_CLOSE_SLOT_HIGHLIGHT_ALPHA;
        }

        CBox highlight_box = CBox{bar_x + slot_box.x, bar_y + slot_box.y, slot_box.width, slot_box.height};
        highlight_box.scale(scale).round();

        CRectPassElement::SRectData highlight;
        highlight.box = highlight_box;
        if (slot == IsleTitleBarSlot_Close) {
          const int rounding = (int)(CORNER_RADIUS * scale);
          highlight.round = rounding;
          highlight.clipBox = highlight_box;
          highlight.box.w += rounding;
          highlight.box.x -= rounding;
        }
        highlight.color = create_hyprland_color_from_argb_with_alpha_multiplied(
            isle_theme_palette.argb[highlight_palette_slot], highlight_alpha * alpha
        );
        highlight.workspacePresentation = presentation;
        g_pHyprRenderer->addPassElement(ctx, makeUnique<CRectPassElement>(highlight));
      }

      SP<Render::ITexture> texture = get_or_create_isle_icon_texture(slot_icon, icon_argb);
      if (!texture)
        continue;

      double icon_centre_x = bar_x + slot_box.x + slot_box.width / 2.0;
      double icon_centre_y = bar_y + slot_box.y + slot_box.height / 2.0;

      CTexPassElement::SRenderData icon;
      icon.tex = texture;
      icon.box = CBox{
          std::round(icon_centre_x * scale - icon_pixel_size / 2.0),
          std::round(icon_centre_y * scale - icon_pixel_size / 2.0),
          (double)icon_pixel_size,
          (double)icon_pixel_size,
      };
      icon.a = alpha * (active ? 1.0f : INACTIVE_ICON_ALPHA);
      icon.workspacePresentation = presentation;
      g_pHyprRenderer->addPassElement(ctx, makeUnique<CTexPassElement>(icon));
    }

    if (!app_icon_looked_up) {
      app_icon_texture =
          get_isle_app_icon_texture_for_window_class_or_load_it_or_the_fallback_into_the_least_recently_used_entry(
              w->metadata().appID().c_str()
          );
      app_icon_looked_up = true;
    }
    const bool app_icon_shown = app_icon_texture && isle_title_bar_has_room_for_app_icon((float)bar_width);
    if (app_icon_shown) {
      const IsleBox app_icon_box = compute_isle_title_bar_app_icon_box();
      CTexPassElement::SRenderData app_icon;
      app_icon.tex = app_icon_texture;
      app_icon.box = CBox{
          std::round((bar_x + app_icon_box.x) * scale),
          std::round((bar_y + app_icon_box.y) * scale),
          (double)icon_pixel_size,
          (double)icon_pixel_size,
      };
      app_icon.a = alpha * (active ? 1.0f : INACTIVE_ICON_ALPHA);
      app_icon.workspacePresentation = presentation;
      g_pHyprRenderer->addPassElement(ctx, makeUnique<CTexPassElement>(app_icon));
    }

    if (!isle_title_bar_has_room_for_title((float)bar_width, app_icon_shown))
      return;
    const std::string &title = w->metadata().title();
    if (title.empty())
      return;

    const IsleBox title_box = compute_isle_title_bar_title_box((float)bar_width, app_icon_shown);
    const int title_font_pixel_size = (int)std::round(TITLE_FONT_SIZE * scale);
    const int title_box_max_width = (int)std::floor(title_box.width * scale) - 2;
    const uint32_t title_argb = isle_theme_palette.argb[ThemePaletteSlot_Base05];

    const SP<Render::ITexture> title_text_texture =
        get_or_render_isle_title_texture(&title_texture, title, title_font_pixel_size, title_box_max_width, title_argb);
    if (!title_text_texture)
      return;

    const Vector2D title_pixel_size = title_text_texture->m_size;
    const double title_left = bar_x + title_box.x;
    const double title_centre_y = bar_y + title_box.y + title_box.height / 2.0;

    CTexPassElement::SRenderData title_text;
    title_text.tex = title_text_texture;
    title_text.box = CBox{
        std::round(title_left * scale),
        std::round(title_centre_y * scale - title_pixel_size.y / 2.0),
        title_pixel_size.x,
        title_pixel_size.y,
    };
    title_text.a = alpha * (active ? 1.0f : INACTIVE_ICON_ALPHA);
    title_text.workspacePresentation = presentation;
    g_pHyprRenderer->addPassElement(ctx, makeUnique<CTexPassElement>(title_text));
  }

  eDecorationType getDecorationType() override { return DECORATION_CUSTOM; }

  void updateWindow(PHLWINDOW) override { damageEntire(); }

  void damageEntire() override {
    const PHLWINDOW w = owningWindow();
    if (!w)
      return;
    CBox box = g_pDecorationPositioner->getWindowDecorationBox(this);
    box.translate(w->presentation().floatingOffset());
    g_pHyprRenderer->damageBox(box);
  }

  bool onInputOnDeco(const eInputType type, const Vector2D &coords, std::any data) override {
    if (type != INPUT_TYPE_BUTTON)
      return false;

    const CBox decoration_box = g_pDecorationPositioner->getWindowDecorationBox(this);
    if (coords.y - decoration_box.y >= HEIGHT)
      return false;

    PHLWINDOW w = owningWindow();
    const IPointer::SButtonEvent *button_event = std::any_cast<IPointer::SButtonEvent>(&data);

    if (!w || !button_event)
      return false;
    const bool window_is_true_fullscreen =
        Fullscreen::controller()->getFullscreenModes(w).internal == Fullscreen::FSMODE_FULLSCREEN;
    if (window_is_true_fullscreen)
      return false;

    const IsleTitleBarButtonEvent event = {
        .slot = find_isle_title_bar_slot_at_bar_x((float)(coords.x - decoration_box.x), (float)decoration_box.w),
        .button = button_event->button,
        .pressed = button_event->state == WL_POINTER_BUTTON_STATE_PRESSED,
        .time_ms = button_event->timeMs,
    };

    // case when if either of the button is hovered or clicked
    if (event.slot != IsleTitleBarSlot_Count) {
      clear_title_press_record_on_press_then_arm_isle_title_bar_slot_on_left_press_or_clear_hover_and_run_its_action_on_left_release_over_it_or_disarm(
          this, w, &event
      );
      return true;
    }

    // case when none of the buttons are hovered or clicked
    disarm_isle_title_bar_slot_and_clear_title_press_record_on_press_then_on_left_press_fill_or_restore_window_on_double_click_or_focus_and_raise_window_and_record_press_and_drag_it_unless_maximized(
        this, w, &event
    );
    return true;
  }

  eDecorationLayer getDecorationLayer() override { return DECORATION_LAYER_OVER; }

  uint64_t getDecorationFlags() override { return DECORATION_ALLOWS_MOUSE_INPUT; }

  std::string getDisplayName() override { return "Islé"; }
};

static void update_isle_title_bar_hovered_slot_and_disarm_pressed_slot_from_cursor(
    IsleTitleBarDecoration *decoration,
    const PHLWINDOW &w,
    const Vector2D &coords
) {
  IsleTitleBarSlot slot = IsleTitleBarSlot_Count;
  if (window_exists_and_is_floating_and_is_not_tagged_to_hide_isle_title_bar(w)) {
    const CBox box = g_pDecorationPositioner->getWindowDecorationBox(decoration);
    const bool inside_bar = box.containsPoint(coords) && coords.y - box.y < HEIGHT;
    if (inside_bar) {
      const PHLWINDOW window_under_cursor = Desktop::viewState()->hitTest().windowAt(
          coords, Desktop::View::ALLOW_FLOATING | Desktop::View::RESERVED_EXTENTS | Desktop::View::INPUT_EXTENTS
      );
      if (window_under_cursor == w)
        slot = find_isle_title_bar_slot_at_bar_x((float)(coords.x - box.x), (float)box.w);
    }
  }
  if (slot == IsleTitleBarSlot_Count)
    decoration->input.pressed_slot = IsleTitleBarSlot_Count;
  if (slot == decoration->input.hovered_slot)
    return;
  decoration->input.hovered_slot = slot;
  decoration->damageEntire();
}

static void
clear_title_press_record_on_press_then_arm_isle_title_bar_slot_on_left_press_or_clear_hover_and_run_its_action_on_left_release_over_it_or_disarm(
    IsleTitleBarDecoration *decoration,
    const PHLWINDOW &w,
    const IsleTitleBarButtonEvent *event
) {
  IsleTitleBarInput *input = &decoration->input;
  if (event->pressed)
    input->has_last_title_press = false;
  if (event->button != BTN_LEFT)
    return;
  if (event->pressed) {
    input->pressed_slot = event->slot;
    decoration->damageEntire();
    return;
  }
  if (event->slot != input->pressed_slot) {
    if (input->pressed_slot != IsleTitleBarSlot_Count) {
      input->pressed_slot = IsleTitleBarSlot_Count;
      decoration->damageEntire();
    }
    return;
  }
  input->pressed_slot = IsleTitleBarSlot_Count;
  input->hovered_slot = IsleTitleBarSlot_Count;
  decoration->damageEntire();
  run_isle_title_bar_slot_action_on_window_restoring_its_saved_box_before_maximizing_if_still_filled_or_its_filled_box_if_maximize_is_refused(
      event->slot, &decoration->fill, w
  );
}

static void
disarm_isle_title_bar_slot_and_clear_title_press_record_on_press_then_on_left_press_fill_or_restore_window_on_double_click_or_focus_and_raise_window_and_record_press_and_drag_it_unless_maximized(
    IsleTitleBarDecoration *decoration,
    const PHLWINDOW &w,
    const IsleTitleBarButtonEvent *event
) {
  IsleTitleBarInput *input = &decoration->input;
  if (input->pressed_slot != IsleTitleBarSlot_Count) {
    input->pressed_slot = IsleTitleBarSlot_Count;
    decoration->damageEntire();
  }
  if (!event->pressed)
    return;
  const bool second_press_of_double_click =
      input->has_last_title_press && event->time_ms - input->last_title_press_time_ms <= DOUBLE_CLICK_DELAY_MS;
  input->has_last_title_press = false;
  if (event->button != BTN_LEFT)
    return;
  if (second_press_of_double_click) {
    fill_window_to_monitor_work_area_within_its_size_hints_keeping_its_bar_on_screen_saving_its_box_or_restore_saved_box_if_still_filled(
        &decoration->fill, w, input->last_title_press_box
    );
    return;
  }
  Desktop::focusState()->fullWindowFocus(w, Desktop::FOCUS_REASON_CLICK);
  Desktop::windowState()->raise(w);
  if (Fullscreen::controller()->isFullscreen(w))
    return;
  input->has_last_title_press = true;
  input->last_title_press_time_ms = event->time_ms;
  input->last_title_press_box = get_window_goal_box(w);
  decoration->fill.drag_restore_pending =
      decoration->fill.filled && input->last_title_press_box == decoration->fill.filled_box;
  decoration->fill.drag_restore_press_cursor = g_pInputManager->getMouseCoordsInternal();
  const SP<Layout::ITarget> target = w->layoutTarget();
  if (target)
    g_layoutManager->beginDragTarget(target, MBIND_MOVE);
}

static CHyprSignalListener isle_window_open_listener;
static CHyprSignalListener isle_window_floating_change_listener;
static CHyprSignalListener isle_config_reloaded_listener;
static CHyprSignalListener isle_window_rules_updated_listener;

static void add_isle_window_decoration_on_window_open(const PHLWINDOW &w) {
  if (w == nullptr)
    return;
  HyprlandAPI::addWindowDecoration(PHANDLE, w, makeShared<IsleTitleBarDecoration>(w));
}

// TODO-UPDATE-COMMENT: the procedure now also runs on a window rules change
// ---
// recalculate_isle_window_decoration_positioning_on_window_floating_change
static void update_isle_window_decoration_on_window_floating_change_or_rules_change(const PHLWINDOW &w) {
  if (w == nullptr)
    return;
  g_pDecorationPositioner->forceRecalcFor(w);
  g_pDecorationPositioner->onWindowUpdate(w);
}

static void fill_isle_theme_palette_and_release_icon_textures_if_changed_on_config_reload() {
  ThemePalette palette;
  theme_palette_fill_from_config_values(&palette);
  if (memcmp(&palette, &isle_theme_palette, sizeof(palette)) == 0)
    return;
  isle_theme_palette = palette;
  release_isle_icon_textures();
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
  PHANDLE = handle;

  // Mismatched Hyprland Header Check
  const std::string COMPOSITOR_HASH = __hyprland_api_get_hash();
  const std::string CLIENT_HASH = __hyprland_api_get_client_hash();
  if (COMPOSITOR_HASH != CLIENT_HASH) {
    add_isle_hyprland_notification_with_text_and_icon("[Islé] Hyprland Version Mismatch", ICON_ERROR);
    throw std::runtime_error("[Islé] Hyprland Version Mismatch");
  }

  if (!theme_palette_register_config_values(PHANDLE, "plugin:isle")) {
    add_isle_hyprland_notification_with_text_and_icon(
        "[Islé] Some theme colours failed to register, using defaults for them", ICON_WARNING
    );
  }
  theme_palette_fill_from_config_values(&isle_theme_palette);
  create_isle_fallback_app_icon_texture();

  isle_config_reloaded_listener = Event::bus()->m_events.config.reloaded.listen(
      fill_isle_theme_palette_and_release_icon_textures_if_changed_on_config_reload
  );
  isle_window_open_listener = Event::bus()->m_events.window.open.listen(add_isle_window_decoration_on_window_open);
  isle_window_floating_change_listener = Event::bus()->m_events.window.floating.listen(
      update_isle_window_decoration_on_window_floating_change_or_rules_change
  );
  isle_window_rules_updated_listener = Event::bus()->m_events.window.updateRules.listen(
      update_isle_window_decoration_on_window_floating_change_or_rules_change
  );

  return {"Islé", "A plugin to add title bars to windows", "ArMonarch", "1.2"};
}

APICALL EXPORT void PLUGIN_EXIT() {
  isle_window_open_listener = nullptr;
  isle_window_floating_change_listener = nullptr;
  isle_window_rules_updated_listener = nullptr;
  isle_config_reloaded_listener = nullptr;
  theme_palette_release_config_values();
  release_isle_icon_textures();
  release_isle_app_icon_textures_and_fallback();
}
