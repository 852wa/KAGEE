/*
 * Headless regression checks: loads kagee.dll into libobs (no OBS Studio window, nothing is written
 * to a config folder), renders small test sources and reads the pixels back.
 *   kagee-headless <kagee.dll> <kagee data dir> <libobs data dir> [libobs-d3d11|libobs-opengl]
 */
#include <windows.h>
#include <obs.h>
#include <util/platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 64

static int failed;

static void check(const char *name, bool ok)
{
	printf("%s  %s\n", ok ? "PASS" : "FAIL", name);
	fflush(stdout);
	failed += !ok;
}

/* ---- a plain colour source (straight alpha, drawn with the current blend state) ---- */

struct solid {
	struct vec4 color;
};

static const char *solid_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return "solid";
}

static void solid_update(void *data, obs_data_t *s)
{
	vec4_from_rgba(&((struct solid *)data)->color, (uint32_t)obs_data_get_int(s, "color"));
}

static void *solid_create(obs_data_t *s, obs_source_t *source)
{
	UNUSED_PARAMETER(source);
	struct solid *d = bzalloc(sizeof(*d));
	solid_update(d, s);
	return d;
}

static void solid_destroy(void *data)
{
	bfree(data);
}

static uint32_t solid_size(void *data)
{
	UNUSED_PARAMETER(data);
	return SIZE;
}

static void solid_render(void *data, gs_effect_t *unused)
{
	UNUSED_PARAMETER(unused);
	gs_effect_t *e = obs_get_base_effect(OBS_EFFECT_SOLID);
	gs_effect_set_vec4(gs_effect_get_param_by_name(e, "color"), &((struct solid *)data)->color);
	while (gs_effect_loop(e, "Solid"))
		gs_draw_sprite(NULL, 0, SIZE, SIZE);
}

static struct obs_source_info solid_info = {
	.id = "test_solid",
	.type = OBS_SOURCE_TYPE_INPUT,
	.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW,
	.get_name = solid_name,
	.create = solid_create,
	.destroy = solid_destroy,
	.update = solid_update,
	.get_width = solid_size,
	.get_height = solid_size,
	.video_render = solid_render,
};

/* ---- helpers ---- */

/* let the graphics thread tick (deferred updates, layer attachment, animation) */
static void ticks(int ms)
{
	os_sleep_ms((uint32_t)ms);
}

static obs_source_t *make(const char *id, const char *name, const char *json)
{
	obs_data_t *s = json ? obs_data_create_from_json(json) : NULL;
	obs_source_t *src = obs_source_create(id, name, s, NULL);
	obs_data_release(s);
	return src;
}

static void set(obs_source_t *src, const char *json)
{
	obs_data_t *s = obs_data_create_from_json(json);
	obs_source_update(src, s);
	obs_data_release(s);
	ticks(80);
}

static void drop_scene(obs_scene_t *scene)
{
	obs_source_remove(obs_scene_get_source(scene)); /* the canvas keeps a reference until then */
	obs_scene_release(scene);
}

/* centre pixel of the source drawn on opaque black, with OBS's default blending */
static void pixel(obs_source_t *src, uint8_t out[4])
{
	memset(out, 0, 4);
	obs_enter_graphics();
	gs_texrender_t *tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	gs_stagesurf_t *st = gs_stagesurface_create(SIZE, SIZE, GS_RGBA);
	if (gs_texrender_begin(tr, SIZE, SIZE)) {
		struct vec4 black;
		vec4_set(&black, 0.0f, 0.0f, 0.0f, 1.0f);
		gs_clear(GS_CLEAR_COLOR, &black, 0.0f, 0);
		gs_ortho(0.0f, SIZE, 0.0f, SIZE, -100.0f, 100.0f);
		gs_blend_state_push();
		gs_reset_blend_state();
		obs_source_video_render(src);
		gs_blend_state_pop();
		gs_texrender_end(tr);
		gs_stage_texture(st, gs_texrender_get_texture(tr));
		uint8_t *data;
		uint32_t line;
		if (gs_stagesurface_map(st, &data, &line)) {
			memcpy(out, data + line * (SIZE / 2) + 4 * (SIZE / 2), 4);
			gs_stagesurface_unmap(st);
		}
	}
	gs_stagesurface_destroy(st);
	gs_texrender_destroy(tr);
	obs_leave_graphics();
}

static bool near_to(int a, int b)
{
	return abs(a - b) <= 3;
}

static long long state(obs_source_t *stage, const char *key)
{
	calldata_t cd = {0};
	proc_handler_call(obs_source_get_proc_handler(stage), "kagee_state", &cd);
	long long v = strcmp(key, "auto") == 0 ? calldata_bool(&cd, key) : calldata_int(&cd, key);
	calldata_free(&cd);
	return v;
}

static void action(obs_source_t *stage, const char *name)
{
	calldata_t cd = {0};
	calldata_set_string(&cd, "name", name);
	proc_handler_call(obs_source_get_proc_handler(stage), "kagee_action", &cd);
	calldata_free(&cd);
	ticks(80);
}

/* ---- checks ---- */

/* A filter with every effect at "no change" must not change a half-transparent source. */
static void test_filter_alpha(void)
{
	static const struct {
		const char *id, *settings;
	} f[] = {
		{"kagee_lens_filter", "{\"ca\":0,\"grain\":0,\"vig_amount\":0}"},
		{"kagee_retro_filter", "{\"mix\":0}"},
		{"kagee_glitch_filter",
		 "{\"base\":1,\"rgb_split\":0,\"block\":0,\"tear\":0,\"color\":0,\"scan\":0}"},
		{"kagee_light_filter", "{\"ambient\":100,\"ambient_color\":4294967295,\"L1_on\":false,"
				       "\"L2_on\":false,\"L3_on\":false,\"L4_on\":false}"},
		{"kagee_grade_filter", "{\"preset\":0}"},
		{"kagee_blur_filter", "{\"mode\":0,\"radius\":0}"},
		{"kagee_glow_filter", "{\"intensity\":0}"},
		{"kagee_trail_filter", "{\"decay\":0}"},
	};
	for (size_t i = 0; i < sizeof(f) / sizeof(f[0]); i++) {
		obs_source_t *src = make("test_solid", "half", "{\"color\":2164260863}"); /* white, alpha 0x80 */
		uint8_t want[4], got[4];
		pixel(src, want);
		obs_source_t *flt = make(f[i].id, "f", f[i].settings);
		obs_source_filter_add(src, flt);
		ticks(80);
		pixel(src, got);
		char name[128];
		snprintf(name, sizeof(name), "neutral %s keeps a 50%% transparent source (%d, want %d)", f[i].id, got[0],
			 want[0]);
		check(name, near_to(got[0], want[0]));
		obs_source_filter_remove(src, flt);
		obs_source_release(flt);
		obs_source_release(src);
	}
}

/* A strong light on a half-transparent source must stay valid premultiplied colour (rgb <= alpha). */
static void test_light_premultiplied(void)
{
	obs_source_t *src = make("test_solid", "half", "{\"color\":2164260863}");
	obs_source_t *flt = make("kagee_light_filter", "f",
				 "{\"ambient\":150,\"ambient_color\":4294967295,\"L1_on\":false,\"L2_on\":false,"
				 "\"L3_on\":false,\"L4_on\":false}");
	obs_source_filter_add(src, flt);
	ticks(80);
	uint8_t got[4];
	pixel(src, got);
	char name[128];
	snprintf(name, sizeof(name), "bright light on a 50%% transparent white source adds no light (%d)", got[0]);
	check(name, near_to(got[0], 128));
	obs_source_filter_remove(src, flt);
	obs_source_release(flt);
	obs_source_release(src);
}

/* The first frames after loading must already show the saved camera and layers. */
static void test_stage_first_frame(void)
{
	obs_source_t *src = make("test_solid", "white", "{\"color\":4294967295}");
	obs_source_t *stage = make("kagee_stage", "stage",
				   "{\"width\":64,\"height\":64,\"l1_on\":true,\"l1_src\":\"white\",\"l1_z\":0,"
				   "\"l2_on\":false,\"l3_on\":false,\"l4_on\":false,\"dof_on\":false,\"hand_amount\":0,"
				   "\"idle_mode\":0,\"edit_smooth\":2.0}");
	ticks(100); /* a 2 s fade-in would still be under way */
	uint8_t got[4];
	pixel(stage, got);
	char name[128];
	snprintf(name, sizeof(name), "stage shows its layer right after loading (%d)", got[0]);
	check(name, got[0] > 250);
	obs_source_release(stage);
	obs_source_release(src);
	ticks(50);
}

static void test_auto_stays_paused(void)
{
	obs_source_t *stage = make("kagee_stage", "stage", "{\"auto_mode\":1,\"auto_interval\":120}");
	ticks(50);
	check("auto switching starts enabled", state(stage, "auto") == 1);
	action(stage, "auto");
	check("auto toggle pauses it", state(stage, "auto") == 0);
	set(stage, "{\"cam_x\":50}");
	check("a camera edit does not resume it", state(stage, "auto") == 0);
	set(stage, "{\"auto_mode\":2}");
	check("choosing another mode turns it on", state(stage, "auto") == 1);
	obs_source_release(stage);
}

/* Quick wheel steps while the stage writes the camera to its settings: none may get lost. */
static void test_wheel_steps(void)
{
	obs_source_t *stage = make("kagee_stage", "stage", "{\"width\":1080,\"height\":1080}");
	ticks(50);
	struct obs_mouse_event ev = {0};
	obs_source_send_mouse_wheel(stage, &ev, 0, -120);
	ticks(300);
	obs_data_t *s = obs_source_get_settings(stage);
	double step = obs_data_get_double(s, "cam_dolly");
	for (int i = 1; i < 60; i++) {
		obs_source_send_mouse_wheel(stage, &ev, 0, -120);
		os_sleep_ms(3);
	}
	ticks(300);
	double got = obs_data_get_double(s, "cam_dolly") / step;
	obs_data_release(s);
	char name[128];
	snprintf(name, sizeof(name), "60 quick mouse wheel steps all count (%.1f)", got);
	check(name, got > 59.9 && got < 60.1);
	obs_source_release(stage);
}

static void test_adjust_follows_rename(void)
{
	obs_scene_t *scene = obs_scene_create("Scene A");
	obs_source_t *adj = make("kagee_adjustment_layer", "adj", "{\"scene\":\"Scene A\"}");
	obs_source_t *src = make("test_solid", "white", "{\"color\":4294967295}");
	obs_scene_add(scene, src);
	obs_scene_add(scene, adj);
	ticks(80);
	uint8_t got[4];
	pixel(adj, got);
	check("adjustment layer draws what is below it", got[0] > 250);
	obs_source_set_name(obs_scene_get_source(scene), "Scene B");
	ticks(120);
	pixel(adj, got);
	check("... and still does after its scene was renamed", got[0] > 250);
	obs_source_release(src);
	obs_source_release(adj);
	drop_scene(scene);
	ticks(50);
}

/* These two crashed OBS with a stack overflow. */
static void test_recursion(void)
{
	uint8_t got[4];
	obs_source_t *adj = make("kagee_adjustment_layer", "adj", NULL);
	obs_source_t *src = make("test_solid", "white", "{\"color\":4294967295}");
	obs_scene_t *outer = obs_scene_create("outer"); /* first: "auto" takes the first scene that has the layer */
	obs_scene_t *inner = obs_scene_create("inner");
	obs_scene_add(inner, src);
	obs_scene_add(inner, adj);
	obs_scene_add(outer, obs_scene_get_source(inner));
	obs_scene_add(outer, adj);
	ticks(80);
	pixel(obs_scene_get_source(inner), got);
	pixel(obs_scene_get_source(outer), got);
	check("the same adjustment layer in a scene and in the scene inside it", got[0] > 250);
	drop_scene(outer);
	drop_scene(inner);
	obs_source_release(adj);
	ticks(80);

	adj = make("kagee_adjustment_layer", "adj2", NULL);
	obs_source_t *stage = make("kagee_stage", "stage", "{\"width\":64,\"height\":64,\"l1_on\":true,\"l1_src\":\"adj2\"}");
	obs_scene_t *scene = obs_scene_create("scene");
	obs_scene_add(scene, stage);
	obs_scene_add(scene, adj);
	ticks(150);
	pixel(obs_scene_get_source(scene), got);
	check("a stage that uses the adjustment layer above it as a layer", true);
	drop_scene(scene);
	obs_source_release(stage);
	obs_source_release(adj);
	obs_source_release(src);
	ticks(80);
}

/* ---- */

static void log_line(int level, const char *fmt, va_list args, void *unused)
{
	UNUSED_PARAMETER(unused);
	if (level > LOG_WARNING)
		return;
	vfprintf(stderr, fmt, args);
	fputc('\n', stderr);
}

int main(int argc, char **argv)
{
	if (argc < 4) {
		fprintf(stderr, "usage: %s kagee.dll kagee-data libobs-data [graphics module]\n", argv[0]);
		return 2;
	}
	base_set_log_handler(log_line, NULL);

	/* the plugin also needs the Qt and frontend DLLs that sit next to obs.dll */
	wchar_t dir[MAX_PATH] = {0};
	GetModuleFileNameW(GetModuleHandleW(L"obs.dll"), dir, MAX_PATH - 1);
	if (wcsrchr(dir, L'\\'))
		*wcsrchr(dir, L'\\') = 0;
	SetDllDirectoryW(dir);

	if (!obs_startup("en-US", NULL, NULL))
		return 3;
	char data[4096];
	snprintf(data, sizeof(data), "%s/", argv[3]);
#pragma warning(suppress : 4996) /* deprecated, but there is no OBS folder layout to rely on here */
	obs_add_data_path(data);
	struct obs_video_info ovi = {.graphics_module = argc > 4 ? argv[4] : "libobs-d3d11",
				     .fps_num = 60,
				     .fps_den = 1,
				     .base_width = SIZE,
				     .base_height = SIZE,
				     .output_width = SIZE,
				     .output_height = SIZE,
				     .output_format = VIDEO_FORMAT_NV12,
				     .gpu_conversion = true,
				     .colorspace = VIDEO_CS_709,
				     .range = VIDEO_RANGE_PARTIAL,
				     .scale_type = OBS_SCALE_BILINEAR};
	int ret = obs_reset_video(&ovi);
	if (ret != OBS_VIDEO_SUCCESS) {
		fprintf(stderr, "obs_reset_video failed: %d\n", ret);
		return 4;
	}
	obs_register_source(&solid_info);
	obs_module_t *module = NULL;
	ret = obs_open_module(&module, argv[1], argv[2]);
	if (ret != MODULE_SUCCESS || !obs_init_module(module)) {
		fprintf(stderr, "could not load the plugin: %d\n", ret);
		return 5;
	}

	ticks(200);
	uint8_t warm_up[4];
	obs_source_t *first = make("test_solid", "first", NULL);
	pixel(first, warm_up); /* the very first draw runs before libobs has set its blend state */
	obs_source_release(first);

	test_filter_alpha();
	test_light_premultiplied();
	test_stage_first_frame();
	test_auto_stays_paused();
	test_wheel_steps();
	test_adjust_follows_rename();
	test_recursion();

	ticks(300);
	obs_shutdown();
	long leaks = bnum_allocs();
	printf("%s: %d failed, %ld allocations left\n", failed ? "FAILED" : "OK", failed, leaks);
	return failed ? 1 : 0;
}
