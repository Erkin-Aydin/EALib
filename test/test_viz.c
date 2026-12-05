#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dynamic_table.h"
#include "record.h"
#include "viz.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ========================================================================= *
 * FILE VERIFICATION HELPERS                                                 *
 * ========================================================================= */

static char *read_entire_file(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    assert(fp != NULL);
    assert(fseek(fp, 0, SEEK_END) == 0);
    long sz = ftell(fp);
    assert(sz > 0);
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1);
    assert(buf != NULL);
    size_t n = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    assert(n == (size_t)sz);
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return buf;
}

static void verify_svg_file(const char *path)
{
    size_t len = 0;
    char *content = read_entire_file(path, &len);
    assert(len > 200);
    assert(strstr(content, "<svg") != NULL);
    assert(strstr(content, "</svg>") != NULL);
    /* Ensure no unguarded NaN/Inf leaked into SVG numeric attributes */
    assert(strstr(content, "=\"nan\"") == NULL);
    assert(strstr(content, "=\"NaN\"") == NULL);
    assert(strstr(content, "=\"inf\"") == NULL);
    assert(strstr(content, "=\"-inf\"") == NULL);
    free(content);
}

static void verify_html_file(const char *path)
{
    size_t len = 0;
    char *content = read_entire_file(path, &len);
    assert(len > 1000);
    assert(strstr(content, "<!DOCTYPE html>") != NULL);
    assert(strstr(content, "window.__EA_VIZ__") != NULL);
    assert(strstr(content, "</html>") != NULL);
    free(content);
}

static void verify_csv_file(const char *path, size_t min_lines)
{
    size_t len = 0;
    char *content = read_entire_file(path, &len);
    size_t lines = 0;
    for (size_t i = 0; i < len; ++i) {
        if (content[i] == '\n') lines++;
    }
    assert(lines >= min_lines);
    free(content);
}

static void make_path(char *out, size_t sz, const char *dir, const char *name)
{
    snprintf(out, sz, "%s/%s", dir, name);
}

/* ========================================================================= *
 * MATHEMATICAL CALLBACKS FOR TESTS & GALLERY                                *
 * ========================================================================= */

static double damped_wave_ctx(double x, void *ctx)
{
    double decay = *(const double *)ctx;
    return exp(-decay * fabs(x)) * cos(3.0 * x);
}

static double reciprocal_with_singularity(double x, void *ctx)
{
    (void)ctx;
    if (fabs(x) < 0.08) return NAN;
    return 1.0 / x;
}

static void lissajous_2d(double t, double *x, double *y, void *ctx)
{
    (void)ctx;
    *x = sin(3.0 * t + M_PI / 4.0);
    *y = sin(4.0 * t);
}

static void trefoil_3d(double t, double *x, double *y, double *z, void *ctx)
{
    (void)ctx;
    *x = sin(t) + 2.0 * sin(2.0 * t);
    *y = cos(t) - 2.0 * cos(2.0 * t);
    *z = -sin(3.0 * t);
}

static void spiral_5d(double t, double *out, size_t dims, void *ctx)
{
    (void)ctx;
    assert(dims == 5);
    out[0] = (1.0 + 0.12 * t) * cos(t);
    out[1] = (1.0 + 0.12 * t) * sin(t);
    out[2] = 0.25 * t;
    out[3] = sin(2.0 * t) * cos(0.5 * t); /* energy / color */
    out[4] = 0.5 + 0.5 * fabs(cos(1.5 * t)); /* amplitude / size */
}

static double sinc_surface(double x, double y, void *ctx)
{
    (void)ctx;
    double r = sqrt(x * x + y * y);
    if (r < 1e-8) return 1.0;
    return sin(r) / r;
}

static double gaussian_interference(double x, double y, void *ctx)
{
    (void)ctx;
    double r1 = (x - 1.2) * (x - 1.2) + (y - 0.8) * (y - 0.8);
    double r2 = (x + 1.2) * (x + 1.2) + (y + 0.8) * (y + 0.8);
    return exp(-0.5 * r1) - 0.85 * exp(-0.6 * r2) + 0.25 * sin(x * y);
}

/* 4D parametric torus: (x, y, z, curvature_field) */
static void torus_4d(double u, double v, double *out, size_t dims, void *ctx)
{
    (void)ctx;
    assert(dims == 4);
    double R = 2.2;
    double r = 0.85;
    out[0] = (R + r * cos(v)) * cos(u);
    out[1] = (R + r * cos(v)) * sin(u);
    out[2] = r * sin(v);
    /* 4th dimension: Gaussian curvature modulated by harmonic wave */
    out[3] = cos(v) / (r * (R + r * cos(v))) + 0.35 * sin(3.0 * u - 2.0 * v);
}

/* 5D time-varying volumetric scalar field: (x, y, z, t) -> wave intensity */
static double wave_field_4d_in(const double *c, size_t in_dims, void *ctx)
{
    (void)ctx;
    assert(in_dims == 4);
    double x = c[0], y = c[1], z = c[2], t = c[3];
    double r = sqrt(x * x + y * y + z * z);
    return exp(-0.35 * r) * cos(2.2 * r - 2.0 * M_PI * t) * (1.0 + 0.3 * sin(x + y));
}

/* N-D coordinate map: (u, v) -> 5D manifold */
static void map_2d_to_5d(const double *in, size_t in_dims,
                         double *out, size_t out_dims, void *ctx)
{
    (void)ctx;
    assert(in_dims == 2 && out_dims == 5);
    double u = in[0], v = in[1];
    out[0] = u;
    out[1] = v;
    out[2] = sin(u) * cos(v);
    out[3] = u * u - v * v;
    out[4] = fabs(u) + fabs(v);
}

/* Deterministic pseudo-random generator for reproducible tests */
static double lcg_uniform(uint64_t *state)
{
    *state = (*state * 6364136223846793005ULL) + 1442695040888963407ULL;
    return (double)((*state >> 11) & 0x1FFFFFFFFFFFFFULL) / (double)(1ULL << 53);
}

static double lcg_normal(uint64_t *state)
{
    double u1 = lcg_uniform(state);
    double u2 = lcg_uniform(state);
    if (u1 < 1e-12) u1 = 1e-12;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* ========================================================================= *
 * TEST SUITES                                                               *
 * ========================================================================= */

static void test_error_handling_and_escaping(const char *out_dir)
{
    assert(ea_plot_save_svg(NULL, "x.svg") == EA_VIZ_ERR_NULL);
    assert(ea_plot_save_html(NULL, "x.html") == EA_VIZ_ERR_NULL);
    assert(ea_plot_save_csv(NULL, "x.csv") == EA_VIZ_ERR_NULL);

    EaPlot *empty = ea_plot_create("Empty <script>alert(1)</script> & \"quotes\"");
    assert(empty != NULL);
    assert(ea_plot_series_count(empty) == 0);
    assert(ea_plot_max_dims(empty) == 0);

    char p_svg[512], p_html[512], p_csv[512];
    make_path(p_svg, sizeof(p_svg), out_dir, "err_empty.svg");
    make_path(p_html, sizeof(p_html), out_dir, "err_empty.html");
    make_path(p_csv, sizeof(p_csv), out_dir, "err_empty.csv");

    assert(ea_plot_save_svg(empty, p_svg) == EA_VIZ_ERR_EMPTY);
    assert(ea_plot_save_html(empty, p_html) == EA_VIZ_ERR_EMPTY);
    assert(ea_plot_save_csv(empty, p_csv) == EA_VIZ_ERR_EMPTY);
    assert(ea_plot_set_size(empty, 50, 50) == EA_VIZ_ERR_RANGE);
    assert(ea_plot_set_axis_range(empty, 0, 5.0, 2.0) == EA_VIZ_ERR_RANGE);
    assert(ea_plot_set_pca_dims(empty, 4, 1) == EA_VIZ_ERR_DIM);

    /* Add a single series with tricky title/label characters and NaN/Inf */
    EaSeries *s = ea_plot_add_series(empty, 2, EA_SERIES_LINE, "a < b & \"c\" </script>");
    assert(s != NULL);
    assert(ea_series_push_1d(s, 1.0) == EA_VIZ_ERR_DIM);
    assert(ea_series_push_2d(s, 0.0, 1.0) == EA_VIZ_OK);
    assert(ea_series_push_2d(s, 1.0, NAN) == EA_VIZ_OK);
    assert(ea_series_push_2d(s, 2.0, INFINITY) == EA_VIZ_OK);
    assert(ea_series_push_2d(s, 3.0, 4.0) == EA_VIZ_OK);
    assert(ea_series_count(s) == 4);
    assert(ea_series_dims(s) == 2);

    assert(ea_plot_save_svg(empty, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(empty, p_html) == EA_VIZ_OK);
    assert(ea_plot_save_csv(empty, p_csv) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    verify_csv_file(p_csv, 5);

    /* Ensure </script> inside title/label was safely escaped in HTML */
    size_t hlen = 0;
    char *hbuf = read_entire_file(p_html, &hlen);
    char *data_start = strstr(hbuf, "window.__EA_VIZ__");
    assert(data_start != NULL);
    char *first_close_script = strstr(data_start, "</script>");
    assert(first_close_script != NULL);
    /* Verify the JSON string escaped the slash in </script> as <\/script> */
    assert(strstr(data_start, "<\\/script>") != NULL);
    free(hbuf);

    ea_plot_free(&empty);
    assert(empty == NULL);
    printf("[PASS] viz error handling, NaN/Inf safety & XML/JSON escaping\n");
}

static void test_1d_arrays_tables_and_histograms(const char *out_dir)
{
    /* 1A: All primitive types + Records + Dynamic Tables via C11 _Generic */
    EaPlot *p1 = ea_plot_create("1D Arrays & EALib Dynamic Tables");
    ea_plot_set_subtitle(p1, "Type-generic C11 dispatch across primitives, records, and dynamic tables");

    double   arr_f64[20];
    float    arr_f32[20];
    int32_t  arr_i32[20];
    uint32_t arr_u32[20];
    int64_t  arr_i64[20];
    uint64_t arr_u64[20];
    struct RecF64 recs[20];

    for (size_t i = 0; i < 20; ++i) {
        arr_f64[i] = 10.0 * sin(0.35 * (double)i);
        arr_f32[i] = (float)(8.0 * cos(0.35 * (double)i));
        arr_i32[i] = (int32_t)i - 10;
        arr_u32[i] = (uint32_t)(i / 2);
        arr_i64[i] = (int64_t)(i % 7) - 3;
        arr_u64[i] = (uint64_t)((i * i) / 40);
        recs[i].key  = 5.0 * sin(0.2 * (double)i + 0.5);
        recs[i].data = NULL;
    }

    EaSeries *s1 = ea_plot_add_1d(p1, arr_f64, 20, "double[]");
    EaSeries *s2 = ea_plot_add_1d(p1, arr_f32, 20, "float[]");
    EaSeries *s3 = ea_plot_add_1d(p1, arr_i32, 20, "int32_t[]");
    EaSeries *s4 = ea_plot_add_1d(p1, arr_u32, 20, "uint32_t[]");
    EaSeries *s5 = ea_plot_add_1d(p1, arr_i64, 20, "int64_t[]");
    EaSeries *s6 = ea_plot_add_1d(p1, arr_u64, 20, "uint64_t[]");
    EaSeries *s7 = ea_plot_add_1d(p1, recs, 20, "RecF64[].key");
    assert(s1 && s2 && s3 && s4 && s5 && s6 && s7);

    ea_series_set_kind(s2, EA_SERIES_LINE_MARKERS);
    ea_series_set_kind(s3, EA_SERIES_STEM);
    ea_series_set_kind(s4, EA_SERIES_STEP);
    ea_series_set_dash(s7, EA_DASH_DASHED);

    /* EALib dynamic table integration */
    struct F64_dt *dt = NULL;
    ea_table_init(&dt);
    for (size_t i = 0; i < 20; ++i) {
        ea_table_insert(dt, 6.0 * sin(0.5 * (double)i));
    }
    EaSeries *sdt = ea_plot_add_dt(p1, dt, "F64_dt");
    assert(sdt != NULL);
    ea_series_set_kind(sdt, EA_SERIES_LINE_MARKERS);
    ea_series_set_marker(sdt, EA_MARKER_DIAMOND, 4.0);

    char p_svg[512], p_html[512];
    make_path(p_svg, sizeof(p_svg), out_dir, "01_1d_arrays_and_tables.svg");
    make_path(p_html, sizeof(p_html), out_dir, "01_1d_arrays_and_tables.html");
    assert(ea_plot_save_svg(p1, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(p1, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);

    ea_table_free(&dt);
    ea_plot_free(&p1);

    /* 1B: 1D Histogram (Freedman-Diaconis auto-binning) */
    uint64_t rng = 42ULL;
    double samples[1200];
    for (size_t i = 0; i < 1200; ++i) {
        samples[i] = (i < 750) ? (-1.5 + 0.8 * lcg_normal(&rng))
                               : ( 2.0 + 1.1 * lcg_normal(&rng));
    }
    EaPlot *ph = ea_plot_create("1D Bimodal Distribution Histogram");
    ea_plot_set_subtitle(ph, "1,200 samples binned automatically via Freedman-Diaconis rule");
    ea_plot_set_dim_label(ph, 0, "Sample Value");
    ea_plot_set_dim_label(ph, 1, "Frequency");
    EaSeries *sh = ea_plot_add_histogram(ph, samples, 1200, 0, "Bimodal Gaussian");
    assert(sh != NULL && ea_series_count(sh) >= 5);

    make_path(p_svg, sizeof(p_svg), out_dir, "02_1d_histogram.svg");
    make_path(p_html, sizeof(p_html), out_dir, "02_1d_histogram.html");
    assert(ea_plot_save_svg(ph, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(ph, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&ph);

    printf("[PASS] viz 1D arrays, records, dynamic tables & histograms\n");
}

static void test_2d_math_curves_and_heatmap(const char *out_dir)
{
    /* 2A: Mathematical functions (direct <math.h> + ctx + singularity) */
    EaPlot *p2 = ea_plot_create("2D Mathematical Curves");
    ea_plot_set_subtitle(p2, "Direct <math.h> callbacks, parameterized curves, and NaN discontinuity handling");
    ea_plot_set_dim_label(p2, 0, "x (radians)");
    ea_plot_set_dim_label(p2, 1, "f(x)");
    ea_plot_set_axis_range(p2, 1, -2.5, 2.5);

    EaSeries *s_sin = ea_plot_add_func(p2, sin, -2.0 * M_PI, 2.0 * M_PI, 300, "sin(x)");
    EaSeries *s_cos = ea_plot_add_func(p2, cos, -2.0 * M_PI, 2.0 * M_PI, 300, "cos(x)");
    double decay = 0.25;
    EaSeries *s_dmp = ea_plot_add_func_ctx(p2, damped_wave_ctx, &decay,
                                           -2.0 * M_PI, 2.0 * M_PI, 300, "e^(-0.25|x|) cos(3x)");
    EaSeries *s_inv = ea_plot_add_func_ctx(p2, reciprocal_with_singularity, NULL,
                                           -2.0 * M_PI, 2.0 * M_PI, 300, "1/x (discontinuous)");
    assert(s_sin && s_cos && s_dmp && s_inv);
    ea_series_set_fill_area(s_dmp, 1);
    ea_series_set_dash(s_cos, EA_DASH_DASHED);
    ea_series_set_dash(s_inv, EA_DASH_DOTTED);

    char p_svg[512], p_html[512];
    make_path(p_svg, sizeof(p_svg), out_dir, "03_2d_math_curves.svg");
    make_path(p_html, sizeof(p_html), out_dir, "03_2d_math_curves.html");
    assert(ea_plot_save_svg(p2, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(p2, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&p2);

    /* 2B: Parametric 2D curve + 2D Heatmap */
    EaPlot *pm = ea_plot_create("2D Scalar Field Heatmap & Lissajous Curve");
    ea_plot_set_subtitle(pm, "Continuous Plasma heatmap overlaid with a 2D parametric Lissajous curve");
    ea_plot_set_colormap(pm, EA_CMAP_PLASMA);
    ea_plot_set_dim_label(pm, 0, "x");
    ea_plot_set_dim_label(pm, 1, "y");
    ea_plot_set_dim_label(pm, 2, "Field Intensity");

    EaSeries *hm = ea_plot_add_heatmap_func(pm, gaussian_interference, NULL,
                                            -2.5, 2.5, 45, -2.5, 2.5, 45, "Interference Field");
    EaSeries *lc = ea_plot_add_parametric_2d(pm, lissajous_2d, NULL,
                                             0.0, 2.0 * M_PI, 400, "Lissajous (3:4)");
    assert(hm && lc);
    ea_series_set_color(lc, "#22d3ee");
    ea_series_set_line_width(lc, 2.4);

    make_path(p_svg, sizeof(p_svg), out_dir, "04_2d_heatmap_parametric.svg");
    make_path(p_html, sizeof(p_html), out_dir, "04_2d_heatmap_parametric.html");
    assert(ea_plot_save_svg(pm, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(pm, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&pm);

    printf("[PASS] viz 2D math curves, parametric curves & heatmaps\n");
}

static void test_3d_surfaces_and_curves(const char *out_dir)
{
    /* 3A: 3D Explicit Surface z = sinc(r) */
    EaPlot *ps = ea_plot_create("3D Surface: Sinc Ripple z = sin(r)/r");
    ea_plot_set_subtitle(ps, "Pure-C shaded 3D mesh with interactive orbit, zoom, and colormap");
    ea_plot_set_colormap(ps, EA_CMAP_VIRIDIS);
    ea_plot_set_camera(ps, 38.0, 28.0, 2.5);
    ea_plot_set_dim_label(ps, 0, "X");
    ea_plot_set_dim_label(ps, 1, "Y");
    ea_plot_set_dim_label(ps, 2, "sin(r)/r");

    EaSeries *surf = ea_plot_add_surface(ps, sinc_surface, NULL,
                                         -9.0, 9.0, 36, -9.0, 9.0, 36, "sinc(r)");
    assert(surf != NULL && ea_series_count(surf) == 36 * 36);

    char p_svg[512], p_html[512];
    make_path(p_svg, sizeof(p_svg), out_dir, "05_3d_surface_sinc.svg");
    make_path(p_html, sizeof(p_html), out_dir, "05_3d_surface_sinc.html");
    assert(ea_plot_save_svg(ps, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(ps, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&ps);

    /* 3B: 3D Trefoil Knot + 3D Scatter Array (Dark Theme) */
    EaPlot *pk = ea_plot_create("3D Parametric Trefoil Knot & Point Cloud");
    ea_plot_set_theme(pk, EA_THEME_DARK);
    ea_plot_set_camera(pk, 52.0, 22.0, 2.6);

    EaSeries *knot = ea_plot_add_parametric_3d(pk, trefoil_3d, NULL,
                                               0.0, 2.0 * M_PI, 360, "Trefoil Knot");
    assert(knot != NULL);
    ea_series_set_line_width(knot, 2.8);
    ea_series_set_color(knot, "#38bdf8");

    double sx[40], sy[40], sz[40];
    for (size_t i = 0; i < 40; ++i) {
        double t = (double)i * (2.0 * M_PI / 40.0);
        trefoil_3d(t, &sx[i], &sy[i], &sz[i], NULL);
    }
    EaSeries *pts = ea_plot_add_3d(pk, sx, sy, sz, 40, "Sample Nodes");
    assert(pts != NULL);
    ea_series_set_color(pts, "#f97316");
    ea_series_set_marker(pts, EA_MARKER_CIRCLE, 4.5);

    make_path(p_svg, sizeof(p_svg), out_dir, "06_3d_trefoil_dark.svg");
    make_path(p_html, sizeof(p_html), out_dir, "06_3d_trefoil_dark.html");
    assert(ea_plot_save_svg(pk, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(pk, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&pk);

    printf("[PASS] viz 3D surfaces, parametric curves & scatter arrays\n");
}

static void test_nd_4d_5d_6d_visualizations(const char *out_dir)
{
    char p_svg[512], p_html[512], p_csv[512];

    /* 4A: 4D Parametric Surface (3D Torus + 4th-dim Curvature Color Channel) */
    EaPlot *p4 = ea_plot_create("4D Parametric Torus: (x, y, z) + Curvature Field");
    ea_plot_set_subtitle(p4, "4th dimension mapped to Turbo colormap on a 3D parametric manifold");
    ea_plot_set_colormap(p4, EA_CMAP_TURBO);
    const char *t_labels[4] = { "X", "Y", "Z", "Curvature + Wave (4th Dim)" };
    ea_plot_set_dim_labels(p4, 4, t_labels);
    ea_plot_set_axis_range(p4, 0, -3.2, 3.2);
    ea_plot_set_axis_range(p4, 1, -3.2, 3.2);
    ea_plot_set_axis_range(p4, 2, -3.2, 3.2);
    ea_plot_set_camera(p4, 38.0, 34.0, 2.5);

    EaSeries *torus = ea_plot_add_parametric_surface_nd(p4, torus_4d, NULL, 4,
                                                        0.0, 2.0 * M_PI, 44,
                                                        0.0, 2.0 * M_PI, 24,
                                                        "4D Torus");
    assert(torus != NULL && ea_series_dims(torus) == 4);

    make_path(p_svg, sizeof(p_svg), out_dir, "07_4d_torus_surface.svg");
    make_path(p_html, sizeof(p_html), out_dir, "07_4d_torus_surface.html");
    assert(ea_plot_save_svg(p4, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(p4, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&p4);

    /* 4B: 5D Animated Volumetric Scalar Field f(x, y, z, t) */
    EaPlot *p5 = ea_plot_create("5D Time-Varying Scalar Field f(x, y, z, t)");
    ea_plot_set_subtitle(p5, "3D spatial axes + Color (field amplitude) + Time animation slider (4th dim)");
    ea_plot_set_colormap(p5, EA_CMAP_COOLWARM);
    const char *f_labels[5] = { "X", "Y", "Z", "Time (t)", "Field Intensity" };
    ea_plot_set_dim_labels(p5, 5, f_labels);

    EaChannelMap ch5 = ea_channel_map_default();
    ch5.x_dim     = 0;
    ch5.y_dim     = 1;
    ch5.z_dim     = 2;
    ch5.color_dim = 4; /* Field value -> Color */
    ch5.size_dim  = 4; /* Field value -> Size  */
    ch5.slice_dim = 3; /* Time -> Interactive animation slider */
    ea_plot_set_channels(p5, ch5);

    double mins[4]    = { -2.5, -2.5, -2.5, 0.0 };
    double maxs[4]    = {  2.5,  2.5,  2.5, 1.0 };
    size_t counts[4]  = {  6,    6,    6,   8   }; /* 1,728 5D points */
    EaSeries *fld = ea_plot_add_scalar_field_nd(p5, wave_field_4d_in, NULL, 4,
                                                mins, maxs, counts, "Spherical Wave");
    assert(fld != NULL && ea_series_dims(fld) == 5 && ea_series_count(fld) == 1728);

    make_path(p_svg, sizeof(p_svg), out_dir, "08_5d_scalar_field.svg");
    make_path(p_html, sizeof(p_html), out_dir, "08_5d_scalar_field.html");
    assert(ea_plot_save_svg(p5, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(p5, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&p5);

    /* 4C: 5D Parametric Curve + 2D->5D Coordinate Map */
    EaPlot *pc5 = ea_plot_create("5D Parametric Spiral Curve");
    const char *sp_labels[5] = { "X", "Y", "Z", "Energy (Color)", "Amplitude (Size)" };
    ea_plot_set_dim_labels(pc5, 5, sp_labels);
    EaSeries *sp = ea_plot_add_parametric_nd(pc5, spiral_5d, NULL, 5,
                                             0.0, 6.0 * M_PI, 260, "5D Helix");
    assert(sp != NULL && ea_series_dims(sp) == 5);
    ea_series_set_kind(sp, EA_SERIES_LINE_MARKERS);

    double m_min[2] = { -1.5, -1.5 };
    double m_max[2] = {  1.5,  1.5 };
    size_t m_cnt[2] = { 6, 6 };
    EaSeries *mp = ea_plot_add_map_nd(pc5, map_2d_to_5d, NULL, 2, 5,
                                      m_min, m_max, m_cnt, "2D->5D Map");
    assert(mp != NULL && ea_series_dims(mp) == 5 && ea_series_count(mp) == 36);

    make_path(p_svg, sizeof(p_svg), out_dir, "09_5d_parametric_curve.svg");
    make_path(p_html, sizeof(p_html), out_dir, "09_5d_parametric_curve.html");
    assert(ea_plot_save_svg(pc5, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(pc5, p_html) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    ea_plot_free(&pc5);

    /* 4D: 6D Multi-Cluster Dataset across Parallel Coords, SPLOM, and PCA (2D & 3D) */
    uint64_t rng = 1337ULL;
    const size_t N = 90;
    const size_t D = 6;
    double cluster_a[90 * 6];
    double cluster_b[90 * 6];
    double cluster_c[90 * 6];
    for (size_t i = 0; i < N; ++i) {
        double z0 = lcg_normal(&rng), z1 = lcg_normal(&rng);
        cluster_a[i * D + 0] = -2.0 + 0.6 * z0;
        cluster_a[i * D + 1] =  1.8 + 0.5 * z0 + 0.3 * z1;
        cluster_a[i * D + 2] =  0.5 + 0.6 * z1;
        cluster_a[i * D + 3] =  4.0 + 0.7 * lcg_normal(&rng);
        cluster_a[i * D + 4] =  1.2 + 0.4 * lcg_normal(&rng);
        cluster_a[i * D + 5] =  0.8 + 0.3 * z0;

        z0 = lcg_normal(&rng); z1 = lcg_normal(&rng);
        cluster_b[i * D + 0] =  2.2 + 0.7 * z0;
        cluster_b[i * D + 1] = -1.2 + 0.5 * z1;
        cluster_b[i * D + 2] =  2.4 + 0.4 * z0 + 0.5 * z1;
        cluster_b[i * D + 3] =  1.5 + 0.5 * lcg_normal(&rng);
        cluster_b[i * D + 4] =  3.8 + 0.6 * lcg_normal(&rng);
        cluster_b[i * D + 5] = -1.5 + 0.5 * z1;

        z0 = lcg_normal(&rng); z1 = lcg_normal(&rng);
        cluster_c[i * D + 0] =  0.0 + 0.6 * z0;
        cluster_c[i * D + 1] =  0.2 + 0.8 * z1;
        cluster_c[i * D + 2] = -2.1 + 0.5 * z0;
        cluster_c[i * D + 3] = -1.0 + 0.6 * lcg_normal(&rng);
        cluster_c[i * D + 4] = -1.5 + 0.5 * lcg_normal(&rng);
        cluster_c[i * D + 5] =  2.5 + 0.4 * z0;
    }

    const char *d6_labels[6] = {
        "Throughput", "Latency", "Memory", "Cache Hit", "Power", "Temp"
    };

    EaPlot *p6 = ea_plot_create("6D Performance Space (Parallel, SPLOM, PCA & 3D+Channels)");
    ea_plot_set_subtitle(p6, "Three 6D clusters with live mode switching in HTML & direct C export");
    ea_plot_set_dim_labels(p6, 6, d6_labels);
    EaSeries *ca = ea_plot_add_nd_rows(p6, cluster_a, N, D, EA_SERIES_SCATTER, "Algorithm A");
    EaSeries *cb = ea_plot_add_nd_rows(p6, cluster_b, N, D, EA_SERIES_SCATTER, "Algorithm B");
    EaSeries *cc = ea_plot_add_nd_rows(p6, cluster_c, N, D, EA_SERIES_SCATTER, "Algorithm C");
    assert(ca && cb && cc);

    /* Parallel coordinates */
    ea_plot_set_view(p6, EA_VIEW_PARALLEL);
    make_path(p_svg, sizeof(p_svg), out_dir, "10_6d_parallel_coords.svg");
    make_path(p_html, sizeof(p_html), out_dir, "10_6d_parallel_coords.html");
    make_path(p_csv, sizeof(p_csv), out_dir, "10_6d_dataset.csv");
    assert(ea_plot_save_svg(p6, p_svg) == EA_VIZ_OK);
    assert(ea_plot_save_html(p6, p_html) == EA_VIZ_OK);
    assert(ea_plot_save_csv(p6, p_csv) == EA_VIZ_OK);
    verify_svg_file(p_svg);
    verify_html_file(p_html);
    verify_csv_file(p_csv, 271);

    /* Scatter-Plot Matrix (SPLOM) */
    ea_plot_set_view(p6, EA_VIEW_SPLOM);
    make_path(p_svg, sizeof(p_svg), out_dir, "11_6d_splom.svg");
    assert(ea_plot_save_svg(p6, p_svg) == EA_VIZ_OK);
    verify_svg_file(p_svg);

    /* PCA 2D and PCA 3D */
    ea_plot_set_view(p6, EA_VIEW_PCA);
    ea_plot_set_pca_dims(p6, 2, 1);
    make_path(p_svg, sizeof(p_svg), out_dir, "12_6d_pca_2d.svg");
    assert(ea_plot_save_svg(p6, p_svg) == EA_VIZ_OK);
    verify_svg_file(p_svg);

    ea_plot_set_pca_dims(p6, 3, 1);
    make_path(p_svg, sizeof(p_svg), out_dir, "13_6d_pca_3d.svg");
    assert(ea_plot_save_svg(p6, p_svg) == EA_VIZ_OK);
    verify_svg_file(p_svg);

    ea_plot_free(&p6);
    printf("[PASS] viz >3D (4D torus, 5D animated scalar field, 5D curve, 6D Parallel/SPLOM/PCA)\n");
}

int main(int argc, char **argv)
{
    const char *out_dir = ".";
    if (argc >= 3 && strcmp(argv[1], "--outdir") == 0) {
        out_dir = argv[2];
    }

    test_error_handling_and_escaping(out_dir);
    test_1d_arrays_tables_and_histograms(out_dir);
    test_2d_math_curves_and_heatmap(out_dir);
    test_3d_surfaces_and_curves(out_dir);
    test_nd_4d_5d_6d_visualizations(out_dir);

    printf("All EALib visualization C11 tests PASSED! Outputs written to: %s\n", out_dir);
    return 0;
}
