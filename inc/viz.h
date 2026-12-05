#ifndef EALIB_VIZ_H
#define EALIB_VIZ_H

#include <stddef.h>
#include <stdint.h>

#include "dynamic_table.h"
#include "ealib_macros.h"
#include "record.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================= *
 * STATUS CODES                                                              *
 * ========================================================================= */

#define EA_VIZ_OK          0
#define EA_VIZ_ERR_NULL    1
#define EA_VIZ_ERR_ALLOC   2
#define EA_VIZ_ERR_DIM     3
#define EA_VIZ_ERR_RANGE   4
#define EA_VIZ_ERR_IO      5
#define EA_VIZ_ERR_EMPTY   6
#define EA_VIZ_ERR_INVALID 7

/* Special channel binding values for EaChannelMap */
#define EA_CHAN_NONE   (-1)
#define EA_CHAN_AUTO   (-2)
#define EA_CHAN_INDEX  (-3)

/* ========================================================================= *
 * ENUMS & CONFIGURATION STRUCTS                                             *
 * ========================================================================= */

typedef enum {
    EA_VIEW_AUTO = 0,
    EA_VIEW_1D,
    EA_VIEW_2D,
    EA_VIEW_3D,
    EA_VIEW_PARALLEL,
    EA_VIEW_SPLOM,
    EA_VIEW_PCA
} EaVizViewMode;

typedef enum {
    EA_SERIES_LINE = 0,
    EA_SERIES_SCATTER,
    EA_SERIES_LINE_MARKERS,
    EA_SERIES_BAR,
    EA_SERIES_STEM,
    EA_SERIES_HISTOGRAM,
    EA_SERIES_SURFACE,
    EA_SERIES_HEATMAP,
    EA_SERIES_STEP
} EaVizSeriesKind;

typedef enum {
    EA_MARKER_NONE = 0,
    EA_MARKER_CIRCLE,
    EA_MARKER_SQUARE,
    EA_MARKER_TRIANGLE,
    EA_MARKER_DIAMOND,
    EA_MARKER_CROSS
} EaVizMarker;

typedef enum {
    EA_DASH_SOLID = 0,
    EA_DASH_DASHED,
    EA_DASH_DOTTED,
    EA_DASH_DASHDOT
} EaVizDash;

typedef enum {
    EA_CMAP_VIRIDIS = 0,
    EA_CMAP_PLASMA,
    EA_CMAP_INFERNO,
    EA_CMAP_TURBO,
    EA_CMAP_COOLWARM,
    EA_CMAP_GRAYSCALE
} EaVizColormap;

typedef enum {
    EA_THEME_LIGHT = 0,
    EA_THEME_DARK
} EaVizTheme;

typedef struct {
    int x_dim;       /* Spatial X axis dimension (EA_CHAN_AUTO, EA_CHAN_INDEX, or >= 0) */
    int y_dim;       /* Spatial Y axis dimension (EA_CHAN_AUTO, EA_CHAN_NONE, or >= 0) */
    int z_dim;       /* Spatial Z axis dimension (EA_CHAN_AUTO, EA_CHAN_NONE, or >= 0) */
    int color_dim;   /* Continuous color channel (EA_CHAN_AUTO, EA_CHAN_NONE, or >= 0) */
    int size_dim;    /* Marker size channel      (EA_CHAN_AUTO, EA_CHAN_NONE, or >= 0) */
    int opacity_dim; /* Opacity channel          (EA_CHAN_NONE or >= 0) */
    int slice_dim;   /* Primary slice/animation slider dim (EA_CHAN_AUTO, EA_CHAN_NONE, or >= 0) */
} EaChannelMap;

typedef struct EaPlot   EaPlot;
typedef struct EaSeries EaSeries;

/* ========================================================================= *
 * MATHEMATICAL CALLBACK TYPEDEFS                                            *
 * ========================================================================= */

typedef double (*ea_func1d_fn)(double x);
typedef double (*ea_func1d_ctx_fn)(double x, void *ctx);
typedef double (*ea_func2d_ctx_fn)(double x, double y, void *ctx);
typedef void   (*ea_param2d_fn)(double t, double *x, double *y, void *ctx);
typedef void   (*ea_param3d_fn)(double t, double *x, double *y, double *z, void *ctx);
typedef void   (*ea_param_nd_fn)(double t, double *out_coords, size_t dims, void *ctx);
typedef void   (*ea_surface_nd_fn)(double u, double v, double *out_coords, size_t dims, void *ctx);
typedef double (*ea_scalar_field_nd_fn)(const double *coords, size_t in_dims, void *ctx);
typedef void   (*ea_map_nd_fn)(const double *in_coords, size_t in_dims,
                               double *out_coords, size_t out_dims, void *ctx);

/* ========================================================================= *
 * PLOT LIFECYCLE & CONFIGURATION                                            *
 * ========================================================================= */

EaChannelMap ea_channel_map_default(void);

EaPlot *ea_plot_create(const char *title);
void    ea_plot_free(EaPlot **plot);

int ea_plot_set_title(EaPlot *plot, const char *title);
int ea_plot_set_subtitle(EaPlot *plot, const char *subtitle);
int ea_plot_set_size(EaPlot *plot, int width, int height);
int ea_plot_set_theme(EaPlot *plot, EaVizTheme theme);
int ea_plot_set_view(EaPlot *plot, EaVizViewMode view);
int ea_plot_set_colormap(EaPlot *plot, EaVizColormap cmap);
int ea_plot_set_channels(EaPlot *plot, EaChannelMap channels);

int ea_plot_set_dim_label(EaPlot *plot, size_t dim, const char *label);
int ea_plot_set_dim_labels(EaPlot *plot, size_t n_dims, const char *const *labels);
int ea_plot_set_axis_range(EaPlot *plot, size_t dim, double min_val, double max_val);
int ea_plot_clear_axis_range(EaPlot *plot, size_t dim);
int ea_plot_set_log_scale(EaPlot *plot, size_t dim, int enabled);

int ea_plot_set_camera(EaPlot *plot, double azimuth_deg, double elevation_deg, double distance);
int ea_plot_set_grid(EaPlot *plot, int enabled);
int ea_plot_set_legend(EaPlot *plot, int enabled);
int ea_plot_set_pca_dims(EaPlot *plot, int pca_dims, int standardize);

size_t ea_plot_series_count(const EaPlot *plot);
size_t ea_plot_max_dims(const EaPlot *plot);

/* ========================================================================= *
 * SERIES BUILDER & STYLING                                                  *
 * ========================================================================= */

EaSeries *ea_plot_add_series(EaPlot *plot, size_t dims, EaVizSeriesKind kind, const char *label);
int ea_series_reserve(EaSeries *s, size_t capacity);
int ea_series_push(EaSeries *s, const double *coords);
int ea_series_push_1d(EaSeries *s, double x);
int ea_series_push_2d(EaSeries *s, double x, double y);
int ea_series_push_3d(EaSeries *s, double x, double y, double z);
int ea_series_push_4d(EaSeries *s, double x, double y, double z, double w);

int ea_series_set_kind(EaSeries *s, EaVizSeriesKind kind);
int ea_series_set_color(EaSeries *s, const char *hex_color);
int ea_series_set_line_width(EaSeries *s, double width);
int ea_series_set_marker(EaSeries *s, EaVizMarker marker, double radius);
int ea_series_set_opacity(EaSeries *s, double opacity);
int ea_series_set_dash(EaSeries *s, EaVizDash dash);
int ea_series_set_colormap(EaSeries *s, EaVizColormap cmap);
int ea_series_set_wireframe(EaSeries *s, int enabled);
int ea_series_set_fill_area(EaSeries *s, int enabled);

size_t ea_series_dims(const EaSeries *s);
size_t ea_series_count(const EaSeries *s);

/* ========================================================================= *
 * RAW ARRAY INPUTS (1D, 2D, 3D, N-D, GRIDS & HISTOGRAMS)                    *
 * ========================================================================= */

#define EALIB_DECL_VIZ_PRIM(Suffix, ElemType) \
    EaSeries *EALIB_CAT(ea_plot_add_1d_, Suffix)( \
        EaPlot *plot, const ElemType *values, size_t n, const char *label); \
    EaSeries *EALIB_CAT(ea_plot_add_histogram_, Suffix)( \
        EaPlot *plot, const ElemType *values, size_t n, size_t n_bins, const char *label); \
    EaSeries *EALIB_CAT(ea_plot_add_2d_, Suffix)( \
        EaPlot *plot, const ElemType *x, const ElemType *y, size_t n, const char *label); \
    EaSeries *EALIB_CAT(ea_plot_add_3d_, Suffix)( \
        EaPlot *plot, const ElemType *x, const ElemType *y, const ElemType *z, size_t n, const char *label)

EALIB_DECL_VIZ_PRIM(f64, double);
EALIB_DECL_VIZ_PRIM(f32, float);
EALIB_DECL_VIZ_PRIM(i32, int32_t);
EALIB_DECL_VIZ_PRIM(i64, int64_t);
EALIB_DECL_VIZ_PRIM(u32, uint32_t);
EALIB_DECL_VIZ_PRIM(u64, uint64_t);

#undef EALIB_DECL_VIZ_PRIM

#define EALIB_DECL_VIZ_REC(Suffix, RecType) \
    EaSeries *EALIB_CAT(ea_plot_add_1d_, Suffix)( \
        EaPlot *plot, const RecType *records, size_t n, const char *label); \
    EaSeries *EALIB_CAT(ea_plot_add_histogram_, Suffix)( \
        EaPlot *plot, const RecType *records, size_t n, size_t n_bins, const char *label)

EALIB_DECL_VIZ_REC(recf64, struct RecF64);
EALIB_DECL_VIZ_REC(recf32, struct RecF32);
EALIB_DECL_VIZ_REC(reci32, struct RecI32);
EALIB_DECL_VIZ_REC(reci64, struct RecI64);
EALIB_DECL_VIZ_REC(recu32, struct RecU32);
EALIB_DECL_VIZ_REC(recu64, struct RecU64);

#undef EALIB_DECL_VIZ_REC

/* Arbitrary N-D arrays (row-major n_points x n_dims, or column-major n_dims x n_points) */
EaSeries *ea_plot_add_nd_rows(EaPlot *plot, const double *data,
                              size_t n_points, size_t n_dims,
                              EaVizSeriesKind kind, const char *label);
EaSeries *ea_plot_add_nd_rows_f32(EaPlot *plot, const float *data,
                                  size_t n_points, size_t n_dims,
                                  EaVizSeriesKind kind, const char *label);
EaSeries *ea_plot_add_nd_cols(EaPlot *plot, const double *const *cols,
                              size_t n_points, size_t n_dims,
                              EaVizSeriesKind kind, const char *label);

/* 2D Grid / Surface / Heatmap from arrays (z_row_major has ny rows of nx elements: z[iy*nx + ix]) */
EaSeries *ea_plot_add_grid(EaPlot *plot,
                           const double *xs, size_t nx,
                           const double *ys, size_t ny,
                           const double *z_row_major,
                           EaVizSeriesKind kind, const char *label);

/* Structured N-D 2-parameter mesh (vertex_rows has nu*nv rows of n_dims doubles) */
EaSeries *ea_plot_add_mesh_nd(EaPlot *plot, const double *vertex_rows,
                              size_t nu, size_t nv, size_t n_dims,
                              const char *label);

/* ========================================================================= *
 * EALIB DYNAMIC TABLE INPUTS                                                *
 * ========================================================================= */

#define EALIB_DECL_VIZ_DT(Name) \
    EaSeries *EALIB_CAT(ea_plot_add_dt_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *T, const char *label); \
    EaSeries *EALIB_CAT(ea_plot_add_dt_2d_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *Tx, \
        const struct EALIB_CAT(Name, _dt) *Ty, const char *label); \
    EaSeries *EALIB_CAT(ea_plot_add_dt_histogram_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *T, \
        size_t n_bins, const char *label)

EALIB_DECL_VIZ_DT(RecI32);
EALIB_DECL_VIZ_DT(RecI64);
EALIB_DECL_VIZ_DT(RecU32);
EALIB_DECL_VIZ_DT(RecU64);
EALIB_DECL_VIZ_DT(RecF32);
EALIB_DECL_VIZ_DT(RecF64);
EALIB_DECL_VIZ_DT(I32);
EALIB_DECL_VIZ_DT(I64);
EALIB_DECL_VIZ_DT(U32);
EALIB_DECL_VIZ_DT(U64);
EALIB_DECL_VIZ_DT(F32);
EALIB_DECL_VIZ_DT(F64);

#undef EALIB_DECL_VIZ_DT

/* ========================================================================= *
 * MATHEMATICAL CURVES, SURFACES & N-D FIELDS                                *
 * ========================================================================= */

/* Explicit 2D curve y = f(x) (accepts standard <math.h> functions directly) */
EaSeries *ea_plot_add_func(EaPlot *plot, ea_func1d_fn f,
                           double x_min, double x_max, size_t samples,
                           const char *label);

/* Parameterized explicit 2D curve y = f(x, ctx) */
EaSeries *ea_plot_add_func_ctx(EaPlot *plot, ea_func1d_ctx_fn f, void *ctx,
                               double x_min, double x_max, size_t samples,
                               const char *label);

/* Parametric curves in 2D, 3D, or arbitrary N-D */
EaSeries *ea_plot_add_parametric_2d(EaPlot *plot, ea_param2d_fn f, void *ctx,
                                    double t_min, double t_max, size_t samples,
                                    const char *label);

EaSeries *ea_plot_add_parametric_3d(EaPlot *plot, ea_param3d_fn f, void *ctx,
                                    double t_min, double t_max, size_t samples,
                                    const char *label);

EaSeries *ea_plot_add_parametric_nd(EaPlot *plot, ea_param_nd_fn f, void *ctx,
                                    size_t dims, double t_min, double t_max,
                                    size_t samples, const char *label);

/* Explicit 3D surface z = f(x, y) and 2D heatmap v = f(x, y) */
EaSeries *ea_plot_add_surface(EaPlot *plot, ea_func2d_ctx_fn f, void *ctx,
                              double x_min, double x_max, size_t nx,
                              double y_min, double y_max, size_t ny,
                              const char *label);

EaSeries *ea_plot_add_heatmap_func(EaPlot *plot, ea_func2d_ctx_fn f, void *ctx,
                                   double x_min, double x_max, size_t nx,
                                   double y_min, double y_max, size_t ny,
                                   const char *label);

/* Parametric 3D or N-D 2-manifold Phi(u, v) in R^dims */
EaSeries *ea_plot_add_parametric_surface_nd(EaPlot *plot, ea_surface_nd_fn f, void *ctx,
                                            size_t dims,
                                            double u_min, double u_max, size_t nu,
                                            double v_min, double v_max, size_t nv,
                                            const char *label);

/* Arbitrary N-D scalar field w = f(x_0, ..., x_{k-1}) -> (in_dims + 1)-D series */
EaSeries *ea_plot_add_scalar_field_nd(EaPlot *plot, ea_scalar_field_nd_fn f, void *ctx,
                                      size_t in_dims,
                                      const double *mins, const double *maxs,
                                      const size_t *counts, const char *label);

/* Arbitrary N-D coordinate map y = F(x) -> out_dims-D series */
EaSeries *ea_plot_add_map_nd(EaPlot *plot, ea_map_nd_fn f, void *ctx,
                             size_t in_dims, size_t out_dims,
                             const double *mins, const double *maxs,
                             const size_t *counts, const char *label);

/* ========================================================================= *
 * OUTPUT / RENDERING BACKENDS                                               *
 * ========================================================================= */

/* Self-contained interactive HTML5/Canvas viewer (zero external dependencies) */
int ea_plot_save_html(const EaPlot *plot, const char *filepath);

/* Publication-quality standalone vector SVG (zero external dependencies) */
int ea_plot_save_svg(const EaPlot *plot, const char *filepath);

/* Export all series data to CSV */
int ea_plot_save_csv(const EaPlot *plot, const char *filepath);

#ifdef __cplusplus
}
#endif

/* ========================================================================= *
 * C11 _Generic TYPE-GENERIC DISPATCH MACROS                                 *
 * ========================================================================= */

#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L

#define EALIB_VIZ_ARR1D_DISPATCH(A, op) _Generic((A), \
    double*:              EALIB_CAT(op, f64),    \
    const double*:        EALIB_CAT(op, f64),    \
    float*:               EALIB_CAT(op, f32),    \
    const float*:         EALIB_CAT(op, f32),    \
    int32_t*:             EALIB_CAT(op, i32),    \
    const int32_t*:       EALIB_CAT(op, i32),    \
    int64_t*:             EALIB_CAT(op, i64),    \
    const int64_t*:       EALIB_CAT(op, i64),    \
    uint32_t*:            EALIB_CAT(op, u32),    \
    const uint32_t*:      EALIB_CAT(op, u32),    \
    uint64_t*:            EALIB_CAT(op, u64),    \
    const uint64_t*:      EALIB_CAT(op, u64),    \
    struct RecF64*:       EALIB_CAT(op, recf64), \
    const struct RecF64*: EALIB_CAT(op, recf64), \
    struct RecF32*:       EALIB_CAT(op, recf32), \
    const struct RecF32*: EALIB_CAT(op, recf32), \
    struct RecI32*:       EALIB_CAT(op, reci32), \
    const struct RecI32*: EALIB_CAT(op, reci32), \
    struct RecI64*:       EALIB_CAT(op, reci64), \
    const struct RecI64*: EALIB_CAT(op, reci64), \
    struct RecU32*:       EALIB_CAT(op, recu32), \
    const struct RecU32*: EALIB_CAT(op, recu32), \
    struct RecU64*:       EALIB_CAT(op, recu64), \
    const struct RecU64*: EALIB_CAT(op, recu64)  \
)

#define EALIB_VIZ_PRIM_DISPATCH(A, op) _Generic((A), \
    double*:         EALIB_CAT(op, f64), \
    const double*:   EALIB_CAT(op, f64), \
    float*:          EALIB_CAT(op, f32), \
    const float*:    EALIB_CAT(op, f32), \
    int32_t*:        EALIB_CAT(op, i32), \
    const int32_t*:  EALIB_CAT(op, i32), \
    int64_t*:        EALIB_CAT(op, i64), \
    const int64_t*:  EALIB_CAT(op, i64), \
    uint32_t*:       EALIB_CAT(op, u32), \
    const uint32_t*: EALIB_CAT(op, u32), \
    uint64_t*:       EALIB_CAT(op, u64), \
    const uint64_t*: EALIB_CAT(op, u64)  \
)

#define EALIB_VIZ_DT_DISPATCH(T, op) _Generic((T), \
    struct RecI32_dt*:       EALIB_CAT(op, RecI32), \
    const struct RecI32_dt*: EALIB_CAT(op, RecI32), \
    struct RecI64_dt*:       EALIB_CAT(op, RecI64), \
    const struct RecI64_dt*: EALIB_CAT(op, RecI64), \
    struct RecU32_dt*:       EALIB_CAT(op, RecU32), \
    const struct RecU32_dt*: EALIB_CAT(op, RecU32), \
    struct RecU64_dt*:       EALIB_CAT(op, RecU64), \
    const struct RecU64_dt*: EALIB_CAT(op, RecU64), \
    struct RecF32_dt*:       EALIB_CAT(op, RecF32), \
    const struct RecF32_dt*: EALIB_CAT(op, RecF32), \
    struct RecF64_dt*:       EALIB_CAT(op, RecF64), \
    const struct RecF64_dt*: EALIB_CAT(op, RecF64), \
    struct I32_dt*:          EALIB_CAT(op, I32),    \
    const struct I32_dt*:    EALIB_CAT(op, I32),    \
    struct I64_dt*:          EALIB_CAT(op, I64),    \
    const struct I64_dt*:    EALIB_CAT(op, I64),    \
    struct U32_dt*:          EALIB_CAT(op, U32),    \
    const struct U32_dt*:    EALIB_CAT(op, U32),    \
    struct U64_dt*:          EALIB_CAT(op, U64),    \
    const struct U64_dt*:    EALIB_CAT(op, U64),    \
    struct F32_dt*:          EALIB_CAT(op, F32),    \
    const struct F32_dt*:    EALIB_CAT(op, F32),    \
    struct F64_dt*:          EALIB_CAT(op, F64),    \
    const struct F64_dt*:    EALIB_CAT(op, F64)     \
)

#define ea_plot_add_1d(plot, arr, n, label) \
    EALIB_VIZ_ARR1D_DISPATCH((arr), ea_plot_add_1d_)((plot), (arr), (n), (label))

#define ea_plot_add_histogram(plot, arr, n, n_bins, label) \
    EALIB_VIZ_ARR1D_DISPATCH((arr), ea_plot_add_histogram_)((plot), (arr), (n), (n_bins), (label))

#define ea_plot_add_2d(plot, x, y, n, label) \
    EALIB_VIZ_PRIM_DISPATCH((x), ea_plot_add_2d_)((plot), (x), (y), (n), (label))

#define ea_plot_add_3d(plot, x, y, z, n, label) \
    EALIB_VIZ_PRIM_DISPATCH((x), ea_plot_add_3d_)((plot), (x), (y), (z), (n), (label))

#define ea_plot_add_dt(plot, T, label) \
    EALIB_VIZ_DT_DISPATCH((T), ea_plot_add_dt_)((plot), (T), (label))

#define ea_plot_add_dt_2d(plot, Tx, Ty, label) \
    EALIB_VIZ_DT_DISPATCH((Tx), ea_plot_add_dt_2d_)((plot), (Tx), (Ty), (label))

#define ea_plot_add_dt_histogram(plot, T, n_bins, label) \
    EALIB_VIZ_DT_DISPATCH((T), ea_plot_add_dt_histogram_)((plot), (T), (n_bins), (label))

#endif /* C11 _Generic */

#endif /* EALIB_VIZ_H */
