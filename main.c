#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <stdlib.h>

static void on_activate(GtkApplication *app, gpointer user_data) {
    GtkWindow *window;
    GtkWidget *wallpaper;

    window = GTK_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(window, "wlframe");
    gtk_window_set_decorated(window, FALSE);

    gtk_layer_init_for_window(window);
    gtk_layer_set_layer(window, GTK_LAYER_SHELL_LAYER_BACKGROUND);
    gtk_layer_set_exclusive_zone(window, -1);
    gtk_window_set_default_size(window, -1, -1);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_TOP, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);

    wallpaper = gtk_picture_new_for_filename((const char *)user_data);
    gtk_picture_set_content_fit(GTK_PICTURE(wallpaper), GTK_CONTENT_FIT_COVER);
    gtk_widget_set_size_request(wallpaper, -1, -1);

    gtk_window_set_child(window, wallpaper);
    gtk_window_present(window);
}

int main(int argc, char **argv) {
    GtkApplication *app;
    int             status;

    if (getenv("WLFRAME_IMAGE_FILE") == NULL) {
        g_print("WLFRAME_IMAGE_FILE env value is not set\n");
        return 1;
    }

    app =
        gtk_application_new("org.roodrax.wlframe", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate),
                     getenv("WLFRAME_IMAGE_FILE"));

    status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);

    return status;
}
