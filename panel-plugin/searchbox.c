/* Windows 11 style search box for xfce4-panel */
#include <gtk/gtk.h>
#include <gio/gdesktopappinfo.h>
#include <libxfce4panel/libxfce4panel.h>

#define MAX_RESULTS 8

/* Only GTK theme colors are used, so light and dark follow automatically */
static const char *CSS =
  "#sb-pil { border-radius: 999px; padding: 0 10px; min-height: 0; outline-style: none;"
  "  color: @theme_text_color; background-color: @theme_base_color;"
  "  background-image: linear-gradient(to bottom, shade(@theme_base_color, 1.18), shade(@theme_base_color, 0.96));"
  "  border: 1px solid alpha(@theme_fg_color, 0.18); box-shadow: inset 0 1px alpha(white, 0.08); }"
  "#sb-pil:focus { border-color: @theme_selected_bg_color; }"
  "#sb-popup { border: 1px solid alpha(@theme_fg_color, 0.25); background-color: @theme_bg_color;"
  "  background-image: linear-gradient(to bottom, shade(@theme_bg_color, 1.10), shade(@theme_bg_color, 0.94));"
  "  box-shadow: inset 0 1px alpha(white, 0.14); }"
  "#sb-popup list { background-color: transparent; }"
  "#sb-popup row { border-radius: 8px; padding: 6px 8px; border: 1px solid transparent; }"
  "#sb-popup row:selected { color: @theme_selected_fg_color; background-color: @theme_selected_bg_color;"
  "  background-image: linear-gradient(to bottom, shade(@theme_selected_bg_color, 1.15), shade(@theme_selected_bg_color, 0.90));"
  "  border-bottom-color: alpha(black, 0.35); box-shadow: inset 0 1px alpha(white, 0.22); }"
  "#sb-popup button { border-radius: 8px; box-shadow: inset 0 1px alpha(white, 0.12), 0 1px 2px alpha(black, 0.30); }"
  "#sb-popup button:backdrop label { color: @theme_fg_color; }";

typedef struct {
  XfcePanelPlugin *plugin;
  GtkWidget *popup, *entry, *list;
} SearchBox;

static void close_popup (SearchBox *sb)
{
  GtkWidget *toplevel = gtk_widget_get_toplevel (sb->entry);

  if (gtk_widget_get_visible (sb->popup))
    {
      gdk_seat_ungrab (gdk_display_get_default_seat (gdk_display_get_default ()));
      gtk_widget_hide (sb->popup);
      xfce_panel_plugin_block_autohide (sb->plugin, FALSE);
    }

  gtk_entry_set_text (GTK_ENTRY (sb->entry), "");
  /* Drop the cursor so the "Search" placeholder comes back */
  if (GTK_IS_WINDOW (toplevel))
    gtk_window_set_focus (GTK_WINDOW (toplevel), NULL);
}

/* Catch clicks outside the popup because panel focus does not always move */
static gboolean popup_mapped (GtkWidget *w, GdkEvent *e, SearchBox *sb)
{
  gdk_seat_grab (gdk_display_get_default_seat (gtk_widget_get_display (w)),
                 gtk_widget_get_window (w), GDK_SEAT_CAPABILITY_ALL_POINTING,
                 TRUE, NULL, NULL, NULL, NULL);
  return FALSE;
}

static gboolean popup_clicked (GtkWidget *w, GdkEventButton *e, SearchBox *sb)
{
  int x, y;

  gdk_window_get_origin (gtk_widget_get_window (w), &x, &y);
  if (e->x_root < x || e->y_root < y
      || e->x_root >= x + gtk_widget_get_allocated_width (w)
      || e->y_root >= y + gtk_widget_get_allocated_height (w))
    close_popup (sb);
  return FALSE;
}

static void add_row (SearchBox *sb, GAppInfo *app)
{
  GtkWidget *row = gtk_list_box_row_new ();
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
  GIcon *icon = g_app_info_get_icon (app);
  GtkWidget *img = icon ? gtk_image_new_from_gicon (icon, GTK_ICON_SIZE_DND)
                        : gtk_image_new_from_icon_name ("application-x-executable", GTK_ICON_SIZE_DND);
  GtkWidget *name = gtk_label_new (g_app_info_get_display_name (app));

  gtk_image_set_pixel_size (GTK_IMAGE (img), 28);
  gtk_label_set_ellipsize (GTK_LABEL (name), PANGO_ELLIPSIZE_END);
  gtk_box_pack_start (GTK_BOX (box), img, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), name, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (row), box);
  g_object_set_data_full (G_OBJECT (row), "app", g_object_ref (app), g_object_unref);
  gtk_container_add (GTK_CONTAINER (sb->list), row);
}

static gint compare_names (gconstpointer a, gconstpointer b)
{
  return g_utf8_collate (g_app_info_get_display_name ((GAppInfo *) a),
                         g_app_info_get_display_name ((GAppInfo *) b));
}

static void update_results (SearchBox *sb)
{
  const char *text = gtk_entry_get_text (GTK_ENTRY (sb->entry));
  int count = 0;

  gtk_container_foreach (GTK_CONTAINER (sb->list), (GtkCallback) G_CALLBACK (gtk_widget_destroy), NULL);

  if (*text == '\0')
    {
      GList *apps = g_list_sort (g_app_info_get_all (), compare_names);
      for (GList *l = apps; l && count < MAX_RESULTS; l = l->next)
        if (g_app_info_should_show (l->data))
          {
            add_row (sb, l->data);
            count++;
          }
      g_list_free_full (apps, g_object_unref);
    }
  else
    {
      char ***groups = g_desktop_app_info_search (text);
      for (int i = 0; groups[i]; i++)
        {
          for (int j = 0; groups[i][j] && count < MAX_RESULTS; j++)
            {
              GDesktopAppInfo *app = g_desktop_app_info_new (groups[i][j]);
              if (app && g_app_info_should_show (G_APP_INFO (app)))
                {
                  add_row (sb, G_APP_INFO (app));
                  count++;
                }
              g_clear_object (&app);
            }
          g_strfreev (groups[i]);
        }
      g_free (groups);
    }

  gtk_widget_show_all (sb->list);
  GtkListBoxRow *first = gtk_list_box_get_row_at_index (GTK_LIST_BOX (sb->list), 0);
  if (first)
    gtk_list_box_select_row (GTK_LIST_BOX (sb->list), first);
}

static void launch_selected (SearchBox *sb, GtkListBoxRow *row)
{
  GError *error = NULL;
  GdkAppLaunchContext *ctx = gdk_display_get_app_launch_context (gdk_display_get_default ());

  gdk_app_launch_context_set_timestamp (ctx, gtk_get_current_event_time ());
  if (row)
    g_app_info_launch (g_object_get_data (G_OBJECT (row), "app"), NULL,
                       G_APP_LAUNCH_CONTEXT (ctx), &error);
  else if (*gtk_entry_get_text (GTK_ENTRY (sb->entry)))
    /* No matching application, so run the text as a command */
    g_spawn_command_line_async (gtk_entry_get_text (GTK_ENTRY (sb->entry)), &error);

  if (error)
    {
      g_warning ("searchbox: %s", error->message);
      g_error_free (error);
    }
  g_object_unref (ctx);
  close_popup (sb);
}

static void enter_pressed (SearchBox *sb)
{
  launch_selected (sb, gtk_list_box_get_selected_row (GTK_LIST_BOX (sb->list)));
}

static void open_appfinder (SearchBox *sb)
{
  g_spawn_command_line_async ("xfce4-appfinder", NULL);
  close_popup (sb);
}

static gboolean key_pressed (GtkWidget *w, GdkEventKey *e, SearchBox *sb)
{
  if (e->keyval == GDK_KEY_Escape)
    {
      close_popup (sb);
      return TRUE;
    }
  if (e->keyval == GDK_KEY_Up || e->keyval == GDK_KEY_Down)
    {
      GtkListBoxRow *row = gtk_list_box_get_selected_row (GTK_LIST_BOX (sb->list));
      int i = row ? gtk_list_box_row_get_index (row) : 0;
      row = gtk_list_box_get_row_at_index (GTK_LIST_BOX (sb->list),
                                           i + (e->keyval == GDK_KEY_Down ? 1 : -1));
      if (row)
        gtk_list_box_select_row (GTK_LIST_BOX (sb->list), row);
      return TRUE;
    }
  return FALSE;
}

static gboolean focus_lost (GtkWidget *w, GdkEvent *e, SearchBox *sb)
{
  close_popup (sb);
  return FALSE;
}

static void open_popup (SearchBox *sb)
{
  int x, y;

  if (gtk_widget_get_visible (sb->popup))
    return;

  xfce_panel_plugin_block_autohide (sb->plugin, TRUE);
  update_results (sb);
  /* Fill and place the window before showing it to avoid flicker */
  gtk_widget_realize (sb->popup);
  xfce_panel_plugin_position_widget (sb->plugin, sb->popup, sb->entry, &x, &y);
  gtk_window_move (GTK_WINDOW (sb->popup), x, y);
  gtk_widget_show (sb->popup);
}

static gboolean pill_clicked (GtkWidget *w, GdkEventButton *e, SearchBox *sb)
{
  if (e->button == 1 && !(e->state & GDK_CONTROL_MASK))
    {
      /* The panel must be asked before the entry can receive typing */
      xfce_panel_plugin_focus_widget (sb->plugin, sb->entry);
      open_popup (sb);
    }
  return FALSE;
}

static void text_changed (SearchBox *sb)
{
  if (gtk_widget_get_visible (sb->popup))
    update_results (sb);
  else if (*gtk_entry_get_text (GTK_ENTRY (sb->entry)))
    open_popup (sb);
}

static gboolean size_changed (XfcePanelPlugin *plugin, gint size, SearchBox *sb)
{
  int row_size = size / xfce_panel_plugin_get_nrows (plugin);
  gboolean horizontal = xfce_panel_plugin_get_mode (plugin) == XFCE_PANEL_PLUGIN_MODE_HORIZONTAL;

  gtk_widget_set_size_request (sb->entry, horizontal ? 220 : row_size, MAX (row_size - 8, 16));
  return TRUE;
}

static void mode_changed (XfcePanelPlugin *plugin, XfcePanelPluginMode mode, SearchBox *sb)
{
  size_changed (plugin, xfce_panel_plugin_get_size (plugin), sb);
}

static void free_data (XfcePanelPlugin *plugin, SearchBox *sb)
{
  gtk_widget_destroy (sb->popup);
  g_free (sb);
}

static void construct (XfcePanelPlugin *plugin)
{
  SearchBox *sb = g_new0 (SearchBox, 1);
  GtkCssProvider *css = gtk_css_provider_new ();
  sb->plugin = plugin;

  gtk_css_provider_load_from_data (css, CSS, -1, NULL);
  gtk_style_context_add_provider_for_screen (gdk_screen_get_default (), GTK_STYLE_PROVIDER (css),
                                             GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref (css);

  /* The panel pill is also the text entry */
  sb->entry = gtk_entry_new ();
  gtk_widget_set_name (sb->entry, "sb-pil");
  gtk_widget_set_valign (sb->entry, GTK_ALIGN_CENTER);
  gtk_entry_set_width_chars (GTK_ENTRY (sb->entry), 1);
  gtk_entry_set_placeholder_text (GTK_ENTRY (sb->entry), "Search");
  gtk_entry_set_icon_from_icon_name (GTK_ENTRY (sb->entry), GTK_ENTRY_ICON_PRIMARY, "edit-find-symbolic");
  gtk_container_add (GTK_CONTAINER (plugin), sb->entry);
  xfce_panel_plugin_add_action_widget (plugin, sb->entry);
  gtk_widget_show (sb->entry);

  /* Search popup */
  sb->popup = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_widget_set_name (sb->popup, "sb-popup");
  gtk_window_set_decorated (GTK_WINDOW (sb->popup), FALSE);
  gtk_window_set_skip_taskbar_hint (GTK_WINDOW (sb->popup), TRUE);
  gtk_window_set_skip_pager_hint (GTK_WINDOW (sb->popup), TRUE);
  /* Keyboard focus stays in the panel entry */
  gtk_window_set_accept_focus (GTK_WINDOW (sb->popup), FALSE);
  gtk_window_set_focus_on_map (GTK_WINDOW (sb->popup), FALSE);
  gtk_window_set_type_hint (GTK_WINDOW (sb->popup), GDK_WINDOW_TYPE_HINT_UTILITY);
  gtk_window_set_keep_above (GTK_WINDOW (sb->popup), TRUE);
  gtk_widget_set_size_request (sb->popup, 420, 500);

  GtkWidget *content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width (GTK_CONTAINER (content), 14);
  sb->list = gtk_list_box_new ();
  GtkWidget *scroll = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_container_add (GTK_CONTAINER (scroll), sb->list);
  GtkWidget *more = gtk_button_new_with_label ("Open Application Finder");
  gtk_box_pack_start (GTK_BOX (content), scroll, TRUE, TRUE, 0);
  gtk_box_pack_start (GTK_BOX (content), more, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (sb->popup), content);
  gtk_widget_show_all (content);

  g_signal_connect (sb->entry, "button-press-event", G_CALLBACK (pill_clicked), sb);
  g_signal_connect (sb->entry, "key-press-event", G_CALLBACK (key_pressed), sb);
  g_signal_connect (sb->entry, "focus-out-event", G_CALLBACK (focus_lost), sb);
  g_signal_connect_swapped (sb->entry, "changed", G_CALLBACK (text_changed), sb);
  g_signal_connect_swapped (sb->entry, "activate", G_CALLBACK (enter_pressed), sb);
  g_signal_connect_swapped (sb->list, "row-activated", G_CALLBACK (launch_selected), sb);
  g_signal_connect_swapped (more, "clicked", G_CALLBACK (open_appfinder), sb);
  g_signal_connect (sb->popup, "map-event", G_CALLBACK (popup_mapped), sb);
  g_signal_connect (sb->popup, "button-press-event", G_CALLBACK (popup_clicked), sb);
  g_signal_connect (sb->popup, "delete-event", G_CALLBACK (gtk_widget_hide_on_delete), NULL);
  g_signal_connect (plugin, "size-changed", G_CALLBACK (size_changed), sb);
  g_signal_connect (plugin, "mode-changed", G_CALLBACK (mode_changed), sb);
  g_signal_connect (plugin, "free-data", G_CALLBACK (free_data), sb);
}

XFCE_PANEL_PLUGIN_REGISTER (construct);
