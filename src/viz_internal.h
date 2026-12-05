#ifndef EALIB_VIZ_INTERNAL_H
#define EALIB_VIZ_INTERNAL_H

#include <stdio.h>
#include <stddef.h>
#include <stdint.h>

#include "viz.h"

typedef struct {
    char *label;
    int has_range;
    double min_val;
    double max_val;
    int log_scale;
} EaAxisConfig;

struct EaSeries {
    char *label;
    size_t dims;
    size_t count;
    size_t capacity;
    double *data;          /* Row-major: count * dims */
    size_t grid_u;         /* >0 for structured 2D mesh/grid (surface/heatmap) */
    size_t grid_v;         /* count == grid_u * grid_v when structured */
    double hist_bin_width; /* Bin width for EA_SERIES_HISTOGRAM */
    EaVizSeriesKind kind;
    char color[32];
    double line_width;
    EaVizMarker marker;
    double marker_radius;
    double opacity;
    EaVizDash dash;
    int has_custom_cmap;
    EaVizColormap cmap;
    int wireframe;
    int fill_area;
};

struct EaPlot {
    char *title;
    char *subtitle;
    int width;
    int height;
    EaVizTheme theme;
    EaVizViewMode view;
    EaVizColormap cmap;
    EaChannelMap channels;
    double cam_azimuth;
    double cam_elevation;
    double cam_distance;
    int show_grid;
    int show_legend;
    int pca_dims;
    int pca_standardize;

    EaAxisConfig *axes;
    size_t axes_count;
    size_t axes_capacity;

    EaSeries **series;
    size_t series_count;
    size_t series_capacity;
};

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} EaRGB;

typedef struct {
    double ticks[32];
    size_t count;
    double nice_min;
    double nice_max;
    double step;
} EaTickList;

typedef struct {
    double *projected;        /* Row-major: total_points * out_dims */
    size_t *series_offsets;   /* Starting point offset per series (length series_count) */
    size_t total_points;
    size_t out_dims;
    size_t in_dims;
    double variance_ratio[3];
} EaPcaResult;

/* Shared helpers implemented in src/viz.c */
char *ea_viz_strdup(const char *s);
const char *ea_viz_default_palette(size_t idx);
EaRGB ea_viz_colormap_rgb(EaVizColormap cmap, double t);
void ea_viz_rgb_hex(EaRGB rgb, char out[8]);

EaVizViewMode ea_viz_resolve_view(const EaPlot *plot);
void ea_viz_resolve_channels(const EaPlot *plot, EaVizViewMode view,
                             int *x_dim, int *y_dim, int *z_dim,
                             int *color_dim, int *size_dim, int *opacity_dim);
const char *ea_viz_dim_label(const EaPlot *plot, int dim, char *buf, size_t buf_sz);
double ea_viz_series_coord(const EaSeries *s, size_t pt_idx, int dim);
void ea_viz_dim_bounds(const EaPlot *plot, int dim, double *out_min, double *out_max);
int ea_viz_dim_log_scale(const EaPlot *plot, int dim);

void ea_viz_nice_ticks(double vmin, double vmax, int max_ticks, EaTickList *out);
void ea_viz_format_tick(double val, char *buf, size_t buf_sz);

int ea_viz_compute_pca(const EaPlot *plot, int out_dims, int standardize, EaPcaResult *out);
void ea_viz_pca_free(EaPcaResult *pca);

void ea_viz_write_xml_escaped(FILE *fp, const char *s);
void ea_viz_write_json_escaped(FILE *fp, const char *s);

#endif /* EALIB_VIZ_INTERNAL_H */
