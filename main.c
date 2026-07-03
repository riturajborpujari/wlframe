#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include <wayland-client.h>

#include "utils.h"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "libs/stb_image.h"
#include "libs/stb_image_resize2.h"
#include "wayland/wlr-layer-shell-unstable-v1.h"

static struct wl_display            *display        = NULL;
struct wl_registry                  *registry       = NULL;
static struct wl_compositor         *compositor     = NULL;
static struct wl_shm                *shm            = NULL;
static struct zwlr_layer_shell_v1   *layer_shell    = NULL;
static struct wl_surface            *surface        = NULL;
static struct zwlr_layer_surface_v1 *layer_surface  = NULL;
struct wl_buffer                    *current_buf    = NULL;
char                                *image_filepath = NULL;

bool shm_format_argb8888_supported = false;

static void cleanup()
{
	wl_display_disconnect(display);
}

static void registry_global(void *data, struct wl_registry *wl_registry,
		uint32_t name, const char *interface, uint32_t version)
{
	(void)data;

	if (strcmp(interface, "wl_compositor") == 0) {
		compositor = wl_registry_bind(wl_registry, name, &wl_compositor_interface, version);
	} else if (strcmp(interface, "wl_shm") == 0) {
		shm = wl_registry_bind(wl_registry, name, &wl_shm_interface, version);
	} else if (strcmp(interface, "zwlr_layer_shell_v1") == 0) {
		layer_shell = wl_registry_bind(wl_registry, name, &zwlr_layer_shell_v1_interface, version);
	}
}

static void registry_global_remove(void *data, struct wl_registry *wl_registry,
		uint32_t name)
{
	(void)data;
	(void)wl_registry;
	(void)name;
	// noop;
}

static struct wl_registry_listener registry_listener = {
	.global        = registry_global,
	.global_remove = registry_global_remove,
};

static void shm_format(void *data, struct wl_shm *shm_obj, uint32_t format)
{
	(void)data;
	(void)shm_obj;
	if (format == WL_SHM_FORMAT_ARGB8888) {
		shm_format_argb8888_supported = true;
	}
}

static struct wl_shm_listener shm_listener = {
	.format = shm_format,
};

static void layer_surface_configure(void *data,
		struct zwlr_layer_surface_v1 *zwlr_layer_surface_v1,
		uint32_t serial,
		uint32_t width,
		uint32_t height)
{
	zwlr_layer_surface_v1_ack_configure(layer_surface, serial);

	zwlr_layer_surface_v1_set_size(layer_surface, width, height);
	if (!shm_format_argb8888_supported) {
		fprintf(stderr, "SHM doesn't support format ARGB8888\n");
		exit(1);
	}

	if (current_buf != NULL) {
		wl_buffer_destroy(current_buf);
		current_buf = NULL;
	}

	int stride = width * 4;
	size_t size = (size_t)stride * (size_t)height;
	int fd = memfd(size);
	if (fd < 0) {
		fprintf(stderr, "Could not create SHM mapping file: %s\n",
				strerror(errno));
		exit(1);
	}

	void *shm_data = mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_SHARED, fd, 0);
	if (shm_data == MAP_FAILED) {
		fprintf(stderr, "Could not create SHM mapping: %s\n", strerror(errno));
		close(fd);
		exit(1);
	}

	FILE *file = fopen(image_filepath, "rb");
	if (file == NULL) {
		fprintf(stderr, "ERROR: Could not open file: %s: %s\n",
				image_filepath, strerror(errno));
		fprintf(stderr, "Falling back to Solid color\n");

		uint32_t *pdata = shm_data;
		for (int y = 0; y < height; ++y) {
			for (int x = 0; x < width; ++x) {
				pdata[y * width + x] = 0xfff5c04b;
			}
		}
	} else {
		int x = 0, y = 0;
		int num_channels = 0;
		stbi_uc *img = stbi_load_from_file(file, &x, &y, &num_channels, 4);
		fclose(file);

		if (img == NULL) {
			uint32_t *pdata = shm_data;
			for (int y = 0; y < height; ++y) {
				for (int x = 0; x < width; ++x) {
					pdata[y * width + x] = 0xfff5c04b;
				}
			}
			return;
		}
		printf("INFO: Loaded Image: %dx%d\n", x, y);

		stbi_uc *img_resized = NULL;
		if (x != width || y != height) {
			img_resized = stbir_resize_uint8_srgb(img, x, y, 0, img_resized, width,
					height, 0, STBIR_RGBA);
			printf("INFO: Resized Image: %dx%d\n", width, height);
			stbi_image_free(img);
		} else {
			img_resized = img;
		}

		// img is RRGGBBAA in memory layout
		// img_data becomes 0xAABBGGRR because of little-endian
		// The following converts and sets the color data in AARRGGBB format
		uint32_t *pdata = shm_data;
		uint32_t *img_data = (uint32_t*)img_resized;
		for (int y = 0; y < height; ++y) {
			for (int x = 0; x < width; ++x) {
				uint32_t rgba = img_data[y * width + x];
				uint32_t argb = (0xFF000000) |    /* Alpha */
					((rgba & 0x00FF0000) >> 16) | /* Blue */
					(rgba & 0x0000FF00) |         /* Green */
					((rgba & 0x000000FF) << 16);  /* Red */
				pdata[y * width + x] = argb;
			}
		}

		free(img_resized);
	}

	struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, size);
	struct wl_buffer *buf = wl_shm_pool_create_buffer(pool, 0, width, height,
			stride, WL_SHM_FORMAT_ARGB8888);
	wl_shm_pool_destroy(pool);
	munmap(shm_data, size);
	close(fd);
	
	wl_surface_attach(surface, buf, 0, 0);
	wl_surface_damage_buffer(surface, 0, 0, width, height);
	wl_surface_commit(surface);

	current_buf = buf;
}

static void layer_surface_closed(void *data,
		struct zwlr_layer_surface_v1 *zwlr_layer_surface_v1)
{
	cleanup();
	exit(0);
}

static struct zwlr_layer_surface_v1_listener layer_surface_listener = {
	.configure = layer_surface_configure,
	.closed    = layer_surface_closed,
};

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "ERROR: Invalid Usage\n");
		fprintf(stderr, "Usage: %s IMAGE_FILEPATH\n", argv[0]);
		return 1;
	}
	image_filepath = argv[1];

	display = wl_display_connect(NULL);
	if (display == NULL) {
		fprintf(stderr,
				"Could not connect to Wayland, is WAYLAND_DISPLAY env set?\n");
		return 1;
	}
	registry= wl_display_get_registry(display);
	wl_registry_add_listener(registry, &registry_listener, NULL);

	wl_display_roundtrip(display);
	if (compositor == NULL) {
		fprintf(stderr, "Initialization failed: wl_compositor not available\n");
		cleanup();
		return 1;
	}
	if (shm == NULL) {
		fprintf(stderr, "Initialization failed: wl_shm not available\n");
		cleanup();
		return 1;
	}
	if (layer_shell == NULL) {
		fprintf(stderr, "Initialization failed: zwlr_layer_shell_v1 not available\n");
		cleanup();
		return 1;
	}

	wl_shm_add_listener(shm, &shm_listener, NULL);

	surface = wl_compositor_create_surface(compositor);
	if (surface == NULL) {
		fprintf(stderr, "Initialization failed: Could not create compositor surface\n");
		cleanup();
		return 1;
	}

	layer_surface = zwlr_layer_shell_v1_get_layer_surface(
			layer_shell,
			surface,
			NULL, /* Let compositor choose an output for us */
			ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND,
			"wlframe");
	if (layer_surface == NULL) {
		fprintf(stderr, "Initialization failed: Could not create Layer\n");
		cleanup();
		return 1;
	}
	zwlr_layer_surface_v1_set_anchor(layer_surface,
			ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
			ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
			ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
			ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
	zwlr_layer_surface_v1_set_exclusive_zone(layer_surface, -1);
	zwlr_layer_surface_v1_add_listener(layer_surface, &layer_surface_listener, NULL);

	wl_surface_commit(surface);
	wl_display_roundtrip(display);
	if (shm_format_argb8888_supported == false) {
		fprintf(stderr, "Initialization failed: SHM doesn't support format ARGB8888\n");
		cleanup();
		return 1;
	}

	while (wl_display_dispatch(display) != -1);

	cleanup();
	return EXIT_SUCCESS;
}
