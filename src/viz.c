#include "viz_internal.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ========================================================================= *
 * INTERNAL UTILITIES, PALETTES & COLORMAPS                                  *
 * ========================================================================= */

char *ea_viz_strdup(const char *s)
{
    if (!s) return NULL;
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1);
    if (!copy) return NULL;
    memcpy(copy, s, len + 1);
    return copy;
}

static const char *const EA_PALETTE[] = {
    "#2563eb", /* Royal blue   */
    "#ea580c", /* Vermilion    */
    "#059669", /* Emerald      */
    "#9333ea", /* Purple       */
    "#d97706", /* Amber        */
    "#0891b2", /* Cyan         */
    "#dc2626", /* Crimson      */
    "#db2777", /* Magenta      */
    "#4f46e5", /* Indigo       */
    "#65a30d"  /* Lime         */
};

const char *ea_viz_default_palette(size_t idx)
{
    size_t n = sizeof(EA_PALETTE) / sizeof(EA_PALETTE[0]);
    return EA_PALETTE[idx % n];
}

typedef struct {
    uint8_t r, g, b;
} CmapStop;

static const CmapStop CMAP_VIRIDIS[9] = {
    { 68,   1,  84}, { 72,  40, 120}, { 62,  73, 137},
    { 49, 104, 142}, { 38, 130, 142}, { 31, 158, 137},
    { 53, 183, 121}, {110, 206,  88}, {253, 231,  37}
};

static const CmapStop CMAP_PLASMA[9] = {
    { 13,   8, 135}, { 75,   3, 161}, {126,   3, 168},
    {168,  34, 150}, {203,  70, 121}, {229, 107,  93},
    {248, 148,  65}, {253, 195,  40}, {240, 249,  33}
};

static const CmapStop CMAP_INFERNO[9] = {
    {  0,   0,   4}, { 27,  12,  65}, { 74,  12, 107},
    {120,  28, 109}, {165,  44,  96}, {207,  68,  70},
    {237, 105,  37}, {251, 155,   6}, {252, 255, 164}
};

static const CmapStop CMAP_TURBO[9] = {
    { 48,  18,  59}, { 67,  91, 205}, { 30, 164, 247},
    { 24, 219, 196}, {122, 246, 105}, {214, 235,  55},
    {253, 174,  52}, {234,  81,  15}, {122,   4,   3}
};

static const CmapStop CMAP_COOLWARM[9] = {
    { 59,  76, 192}, { 98, 130, 234}, {141, 176, 254},
    {184, 208, 249}, {221, 221, 221}, {245, 196, 173},
    {244, 154, 123}, {222,  96,  77}, {180,   4,  38}
};

static const CmapStop CMAP_GRAYSCALE[9] = {
    { 16,  16,  16}, { 46,  46,  46}, { 76,  76,  76},
    {106, 106, 106}, {136, 136, 136}, {166, 166, 166},
    {196, 196, 196}, {224, 224, 224}, {248, 248, 248}
};

EaRGB ea_viz_colormap_rgb(EaVizColormap cmap, double t)
{
    if (!isfinite(t) || t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    const CmapStop *stops = CMAP_VIRIDIS;
    switch (cmap) {
        case EA_CMAP_VIRIDIS:   stops = CMAP_VIRIDIS;   break;
        case EA_CMAP_PLASMA:    stops = CMAP_PLASMA;    break;
        case EA_CMAP_INFERNO:   stops = CMAP_INFERNO;   break;
        case EA_CMAP_TURBO:     stops = CMAP_TURBO;     break;
        case EA_CMAP_COOLWARM:  stops = CMAP_COOLWARM;  break;
        case EA_CMAP_GRAYSCALE: stops = CMAP_GRAYSCALE; break;
        default:                stops = CMAP_VIRIDIS;   break;
    }

    double scaled = t * 8.0;
    size_t idx = (size_t)scaled;
    if (idx >= 8) {
        EaRGB out = { stops[8].r, stops[8].g, stops[8].b };
        return out;
    }
    double frac = scaled - (double)idx;
    EaRGB out;
    out.r = (uint8_t)(stops[idx].r + frac * (stops[idx + 1].r - stops[idx].r) + 0.5);
    out.g = (uint8_t)(stops[idx].g + frac * (stops[idx + 1].g - stops[idx].g) + 0.5);
    out.b = (uint8_t)(stops[idx].b + frac * (stops[idx + 1].b - stops[idx].b) + 0.5);
    return out;
}

void ea_viz_rgb_hex(EaRGB rgb, char out[8])
{
    snprintf(out, 8, "#%02x%02x%02x", (unsigned)rgb.r, (unsigned)rgb.g, (unsigned)rgb.b);
}

void ea_viz_write_xml_escaped(FILE *fp, const char *s)
{
    if (!fp || !s) return;
    for (const char *p = s; *p; ++p) {
        switch (*p) {
            case '&':  fputs("&amp;", fp);  break;
            case '<':  fputs("&lt;", fp);   break;
            case '>':  fputs("&gt;", fp);   break;
            case '"':  fputs("&quot;", fp); break;
            case '\'': fputs("&#39;", fp);  break;
            default:   fputc(*p, fp);       break;
        }
    }
}

void ea_viz_write_json_escaped(FILE *fp, const char *s)
{
    if (!fp) return;
    fputc('"', fp);
    if (s) {
        char prev = '\0';
        for (const char *p = s; *p; ++p) {
            unsigned char c = (unsigned char)*p;
            switch (c) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp);  break;
                case '\f': fputs("\\f", fp);  break;
                case '\n': fputs("\\n", fp);  break;
                case '\r': fputs("\\r", fp);  break;
                case '\t': fputs("\\t", fp);  break;
                case '/':
                    /* Prevent </script> breakout inside HTML <script> tags */
                    if (prev == '<') fputs("\\/", fp);
                    else fputc('/', fp);
                    break;
                default:
                    if (c < 0x20) fprintf(fp, "\\u%04x", (unsigned)c);
                    else fputc((int)c, fp);
                    break;
            }
            prev = *p;
        }
    }
    fputc('"', fp);
}

/* ========================================================================= *
 * NICE TICKS (Heckbert Algorithm)                                           *
 * ========================================================================= */

static double nice_number(double range, int round_val)
{
    if (range <= 0.0 || !isfinite(range)) return 1.0;
    double exponent = floor(log10(range));
    double fraction = range / pow(10.0, exponent);
    double nice_frac;

    if (round_val) {
        if (fraction < 1.5)      nice_frac = 1.0;
        else if (fraction < 3.0) nice_frac = 2.0;
        else if (fraction < 7.0) nice_frac = 5.0;
        else                     nice_frac = 10.0;
    } else {
        if (fraction <= 1.0)     nice_frac = 1.0;
        else if (fraction <= 2.0) nice_frac = 2.0;
        else if (fraction <= 5.0) nice_frac = 5.0;
        else                      nice_frac = 10.0;
    }
    return nice_frac * pow(10.0, exponent);
}

void ea_viz_nice_ticks(double vmin, double vmax, int max_ticks, EaTickList *out)
{
    if (!out) return;
    out->count = 0;

    if (!isfinite(vmin) || !isfinite(vmax)) {
        vmin = 0.0;
        vmax = 1.0;
    }
    if (vmin > vmax) {
        double tmp = vmin;
        vmin = vmax;
        vmax = tmp;
    }
    if (vmax - vmin < 1e-12 * (fabs(vmin) + fabs(vmax) + 1.0)) {
        double pad = (fabs(vmin) > 1e-9) ? fabs(vmin) * 0.1 : 1.0;
        vmin -= pad;
        vmax += pad;
    }
    if (max_ticks < 2) max_ticks = 2;
    if (max_ticks > 20) max_ticks = 20;

    double range = nice_number(vmax - vmin, 0);
    double step  = nice_number(range / (double)(max_ticks - 1), 1);
    if (step <= 0.0 || !isfinite(step)) step = (vmax - vmin) / (double)(max_ticks - 1);

    double graph_min = floor(vmin / step) * step;
    double graph_max = ceil(vmax / step) * step;

    out->nice_min = graph_min;
    out->nice_max = graph_max;
    out->step     = step;

    double eps = step * 1e-6;
    for (double x = graph_min; x <= graph_max + eps && out->count < 32; x += step) {
        double cleaned = (fabs(x) < eps) ? 0.0 : x;
        out->ticks[out->count++] = cleaned;
    }
}

void ea_viz_format_tick(double val, char *buf, size_t buf_sz)
{
    if (!buf || buf_sz == 0) return;
    if (!isfinite(val)) {
        snprintf(buf, buf_sz, "NaN");
        return;
    }
    if (fabs(val) < 1e-12) val = 0.0;
    double a = fabs(val);
    if (a != 0.0 && (a >= 1e5 || a < 1e-3)) {
        snprintf(buf, buf_sz, "%.2e", val);
    } else {
        snprintf(buf, buf_sz, "%.4g", val);
    }
}

/* ========================================================================= *
 * PLOT LIFECYCLE & CONFIGURATION                                            *
 * ========================================================================= */

EaChannelMap ea_channel_map_default(void)
{
    EaChannelMap m;
    m.x_dim       = EA_CHAN_AUTO;
    m.y_dim       = EA_CHAN_AUTO;
    m.z_dim       = EA_CHAN_AUTO;
    m.color_dim   = EA_CHAN_AUTO;
    m.size_dim    = EA_CHAN_AUTO;
    m.opacity_dim = EA_CHAN_NONE;
    m.slice_dim   = EA_CHAN_AUTO;
    return m;
}

static int ensure_axis_slot(EaPlot *plot, size_t dim)
{
    if (dim < plot->axes_count) return EA_VIZ_OK;
    size_t needed = dim + 1;
    if (needed > plot->axes_capacity) {
        size_t new_cap = plot->axes_capacity ? plot->axes_capacity * 2 : 8;
        while (new_cap < needed) new_cap *= 2;
        EaAxisConfig *arr = (EaAxisConfig *)realloc(plot->axes, new_cap * sizeof(EaAxisConfig));
        if (!arr) return EA_VIZ_ERR_ALLOC;
        plot->axes = arr;
        plot->axes_capacity = new_cap;
    }
    for (size_t i = plot->axes_count; i < needed; ++i) {
        plot->axes[i].label     = NULL;
        plot->axes[i].has_range = 0;
        plot->axes[i].min_val   = 0.0;
        plot->axes[i].max_val   = 0.0;
        plot->axes[i].log_scale = 0;
    }
    plot->axes_count = needed;
    return EA_VIZ_OK;
}

EaPlot *ea_plot_create(const char *title)
{
    EaPlot *plot = (EaPlot *)calloc(1, sizeof(EaPlot));
    if (!plot) return NULL;

    plot->title           = ea_viz_strdup(title ? title : "EALib Visualization");
    plot->subtitle        = NULL;
    plot->width           = 1000;
    plot->height          = 680;
    plot->theme           = EA_THEME_LIGHT;
    plot->view            = EA_VIEW_AUTO;
    plot->cmap            = EA_CMAP_VIRIDIS;
    plot->channels        = ea_channel_map_default();
    plot->cam_azimuth     = 42.0;
    plot->cam_elevation   = 26.0;
    plot->cam_distance    = 2.6;
    plot->show_grid       = 1;
    plot->show_legend     = 1;
    plot->pca_dims        = 2;
    plot->pca_standardize = 1;
    return plot;
}

static void series_free(EaSeries *s)
{
    if (!s) return;
    free(s->label);
    free(s->data);
    free(s);
}

void ea_plot_free(EaPlot **plot_ptr)
{
    if (!plot_ptr || !*plot_ptr) return;
    EaPlot *plot = *plot_ptr;

    free(plot->title);
    free(plot->subtitle);

    for (size_t i = 0; i < plot->axes_count; ++i) {
        free(plot->axes[i].label);
    }
    free(plot->axes);

    for (size_t i = 0; i < plot->series_count; ++i) {
        series_free(plot->series[i]);
    }
    free(plot->series);

    free(plot);
    *plot_ptr = NULL;
}

int ea_plot_set_title(EaPlot *plot, const char *title)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    char *copy = title ? ea_viz_strdup(title) : NULL;
    if (title && !copy) return EA_VIZ_ERR_ALLOC;
    free(plot->title);
    plot->title = copy;
    return EA_VIZ_OK;
}

int ea_plot_set_subtitle(EaPlot *plot, const char *subtitle)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    char *copy = subtitle ? ea_viz_strdup(subtitle) : NULL;
    if (subtitle && !copy) return EA_VIZ_ERR_ALLOC;
    free(plot->subtitle);
    plot->subtitle = copy;
    return EA_VIZ_OK;
}

int ea_plot_set_size(EaPlot *plot, int width, int height)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    if (width < 200 || height < 200) return EA_VIZ_ERR_RANGE;
    plot->width  = width;
    plot->height = height;
    return EA_VIZ_OK;
}

int ea_plot_set_theme(EaPlot *plot, EaVizTheme theme)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    plot->theme = theme;
    return EA_VIZ_OK;
}

int ea_plot_set_view(EaPlot *plot, EaVizViewMode view)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    plot->view = view;
    return EA_VIZ_OK;
}

int ea_plot_set_colormap(EaPlot *plot, EaVizColormap cmap)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    plot->cmap = cmap;
    return EA_VIZ_OK;
}

int ea_plot_set_channels(EaPlot *plot, EaChannelMap channels)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    plot->channels = channels;
    return EA_VIZ_OK;
}

int ea_plot_set_dim_label(EaPlot *plot, size_t dim, const char *label)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    int rc = ensure_axis_slot(plot, dim);
    if (rc != EA_VIZ_OK) return rc;
    char *copy = label ? ea_viz_strdup(label) : NULL;
    if (label && !copy) return EA_VIZ_ERR_ALLOC;
    free(plot->axes[dim].label);
    plot->axes[dim].label = copy;
    return EA_VIZ_OK;
}

int ea_plot_set_dim_labels(EaPlot *plot, size_t n_dims, const char *const *labels)
{
    if (!plot || (n_dims > 0 && !labels)) return EA_VIZ_ERR_NULL;
    for (size_t d = 0; d < n_dims; ++d) {
        int rc = ea_plot_set_dim_label(plot, d, labels[d]);
        if (rc != EA_VIZ_OK) return rc;
    }
    return EA_VIZ_OK;
}

int ea_plot_set_axis_range(EaPlot *plot, size_t dim, double min_val, double max_val)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    if (!isfinite(min_val) || !isfinite(max_val) || min_val >= max_val) {
        return EA_VIZ_ERR_RANGE;
    }
    int rc = ensure_axis_slot(plot, dim);
    if (rc != EA_VIZ_OK) return rc;
    plot->axes[dim].has_range = 1;
    plot->axes[dim].min_val   = min_val;
    plot->axes[dim].max_val   = max_val;
    return EA_VIZ_OK;
}

int ea_plot_clear_axis_range(EaPlot *plot, size_t dim)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    if (dim < plot->axes_count) {
        plot->axes[dim].has_range = 0;
    }
    return EA_VIZ_OK;
}

int ea_plot_set_log_scale(EaPlot *plot, size_t dim, int enabled)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    int rc = ensure_axis_slot(plot, dim);
    if (rc != EA_VIZ_OK) return rc;
    plot->axes[dim].log_scale = enabled ? 1 : 0;
    return EA_VIZ_OK;
}

int ea_plot_set_camera(EaPlot *plot, double azimuth_deg, double elevation_deg, double distance)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    if (!isfinite(azimuth_deg) || !isfinite(elevation_deg) || !isfinite(distance)
        || distance < 0.0 || (distance > 0.0 && distance <= 0.2)) {
        return EA_VIZ_ERR_RANGE;
    }
    plot->cam_azimuth   = azimuth_deg;
    plot->cam_elevation = elevation_deg;
    plot->cam_distance  = distance;
    return EA_VIZ_OK;
}

int ea_plot_set_grid(EaPlot *plot, int enabled)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    plot->show_grid = enabled ? 1 : 0;
    return EA_VIZ_OK;
}

int ea_plot_set_legend(EaPlot *plot, int enabled)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    plot->show_legend = enabled ? 1 : 0;
    return EA_VIZ_OK;
}

int ea_plot_set_pca_dims(EaPlot *plot, int pca_dims, int standardize)
{
    if (!plot) return EA_VIZ_ERR_NULL;
    if (pca_dims != 2 && pca_dims != 3) return EA_VIZ_ERR_DIM;
    plot->pca_dims        = pca_dims;
    plot->pca_standardize = standardize ? 1 : 0;
    return EA_VIZ_OK;
}

size_t ea_plot_series_count(const EaPlot *plot)
{
    return plot ? plot->series_count : 0;
}

size_t ea_plot_max_dims(const EaPlot *plot)
{
    if (!plot) return 0;
    size_t max_d = 0;
    for (size_t i = 0; i < plot->series_count; ++i) {
        if (plot->series[i]->dims > max_d) {
            max_d = plot->series[i]->dims;
        }
    }
    return max_d;
}

/* ========================================================================= *
 * VIEW & CHANNEL RESOLUTION                                                 *
 * ========================================================================= */

EaVizViewMode ea_viz_resolve_view(const EaPlot *plot)
{
    if (!plot) return EA_VIEW_2D;
    if (plot->view != EA_VIEW_AUTO) return plot->view;

    size_t max_d = ea_plot_max_dims(plot);
    int has_surface = 0;
    int has_heatmap = 0;
    for (size_t i = 0; i < plot->series_count; ++i) {
        if (plot->series[i]->kind == EA_SERIES_SURFACE) has_surface = 1;
        if (plot->series[i]->kind == EA_SERIES_HEATMAP) has_heatmap = 1;
    }

    if (has_surface) return EA_VIEW_3D;
    if (has_heatmap && max_d <= 3) return EA_VIEW_2D;
    if (max_d >= 3) return EA_VIEW_3D;
    if (max_d == 2) return EA_VIEW_2D;
    return EA_VIEW_1D;
}

static int sanitize_dim(int d, size_t max_d, int allow_index)
{
    if (d == EA_CHAN_INDEX) return allow_index ? EA_CHAN_INDEX : EA_CHAN_NONE;
    if (d < 0) return EA_CHAN_NONE;
    if ((size_t)d >= max_d) return EA_CHAN_NONE;
    return d;
}

void ea_viz_resolve_channels(const EaPlot *plot, EaVizViewMode view,
                             int *x_dim, int *y_dim, int *z_dim,
                             int *color_dim, int *size_dim, int *opacity_dim)
{
    size_t max_d = ea_plot_max_dims(plot);
    EaChannelMap ch = plot ? plot->channels : ea_channel_map_default();

    int has_surface = 0;
    int has_heatmap = 0;
    if (plot) {
        for (size_t i = 0; i < plot->series_count; ++i) {
            if (plot->series[i]->kind == EA_SERIES_SURFACE) has_surface = 1;
            if (plot->series[i]->kind == EA_SERIES_HEATMAP) has_heatmap = 1;
        }
    }

    int xd = ch.x_dim;
    int yd = ch.y_dim;
    int zd = ch.z_dim;
    int cd = ch.color_dim;
    int sd = ch.size_dim;
    int od = ch.opacity_dim;

    if (view == EA_VIEW_1D) {
        if (xd == EA_CHAN_AUTO) xd = (max_d == 1) ? EA_CHAN_INDEX : 0;
        if (yd == EA_CHAN_AUTO) yd = (max_d == 1) ? 0 : (max_d >= 2 ? 1 : EA_CHAN_NONE);
        if (zd == EA_CHAN_AUTO) zd = EA_CHAN_NONE;
        if (cd == EA_CHAN_AUTO) cd = (max_d >= 3) ? 2 : EA_CHAN_NONE;
        if (sd == EA_CHAN_AUTO) sd = (max_d >= 4) ? 3 : EA_CHAN_NONE;
    } else if (view == EA_VIEW_2D) {
        if (xd == EA_CHAN_AUTO) xd = (max_d == 1) ? EA_CHAN_INDEX : 0;
        if (yd == EA_CHAN_AUTO) yd = (max_d == 1) ? 0 : (max_d >= 2 ? 1 : EA_CHAN_NONE);
        if (zd == EA_CHAN_AUTO) zd = EA_CHAN_NONE;
        if (cd == EA_CHAN_AUTO) cd = (max_d >= 3 || has_heatmap) ? 2 : EA_CHAN_NONE;
        if (sd == EA_CHAN_AUTO) sd = (max_d >= 4) ? 3 : EA_CHAN_NONE;
    } else if (view == EA_VIEW_3D) {
        if (xd == EA_CHAN_AUTO) xd = (max_d >= 1) ? 0 : EA_CHAN_INDEX;
        if (yd == EA_CHAN_AUTO) yd = (max_d >= 2) ? 1 : EA_CHAN_NONE;
        if (zd == EA_CHAN_AUTO) zd = (max_d >= 3) ? 2 : EA_CHAN_NONE;
        if (cd == EA_CHAN_AUTO) {
            if (max_d >= 4) cd = 3;
            else if (has_surface && max_d >= 3) cd = 2;
            else cd = EA_CHAN_NONE;
        }
        if (sd == EA_CHAN_AUTO) sd = (max_d >= 5) ? 4 : EA_CHAN_NONE;
    } else {
        /* PARALLEL, SPLOM, PCA */
        if (xd == EA_CHAN_AUTO) xd = (max_d >= 1) ? 0 : EA_CHAN_INDEX;
        if (yd == EA_CHAN_AUTO) yd = (max_d >= 2) ? 1 : EA_CHAN_NONE;
        if (zd == EA_CHAN_AUTO) zd = (max_d >= 3) ? 2 : EA_CHAN_NONE;
        if (cd == EA_CHAN_AUTO) {
            if (plot && plot->series_count == 1 && max_d >= 4) cd = (int)(max_d - 1);
            else cd = EA_CHAN_NONE;
        }
        if (sd == EA_CHAN_AUTO) sd = EA_CHAN_NONE;
    }

    if (x_dim)       *x_dim       = sanitize_dim(xd, max_d, 1);
    if (y_dim)       *y_dim       = sanitize_dim(yd, max_d, 1);
    if (z_dim)       *z_dim       = sanitize_dim(zd, max_d, 1);
    if (color_dim)   *color_dim   = sanitize_dim(cd, max_d, 0);
    if (size_dim)    *size_dim    = sanitize_dim(sd, max_d, 0);
    if (opacity_dim) *opacity_dim = sanitize_dim(od, max_d, 0);
}

const char *ea_viz_dim_label(const EaPlot *plot, int dim, char *buf, size_t buf_sz)
{
    if (!buf || buf_sz == 0) return "";
    if (dim == EA_CHAN_INDEX) {
        snprintf(buf, buf_sz, "Index");
        return buf;
    }
    if (dim < 0) {
        buf[0] = '\0';
        return buf;
    }
    if (plot && (size_t)dim < plot->axes_count && plot->axes[dim].label) {
        snprintf(buf, buf_sz, "%s", plot->axes[dim].label);
        return buf;
    }
    static const char *const defaults[4] = { "X", "Y", "Z", "W" };
    if (dim < 4) {
        snprintf(buf, buf_sz, "%s", defaults[dim]);
    } else {
        snprintf(buf, buf_sz, "Dim %d", dim);
    }
    return buf;
}

double ea_viz_series_coord(const EaSeries *s, size_t pt_idx, int dim)
{
    if (!s || pt_idx >= s->count) return NAN;
    if (dim == EA_CHAN_INDEX) return (double)pt_idx;
    if (dim < 0) return 0.0;
    if ((size_t)dim >= s->dims) return 0.0;
    return s->data[pt_idx * s->dims + (size_t)dim];
}

int ea_viz_dim_log_scale(const EaPlot *plot, int dim)
{
    if (!plot || dim < 0 || (size_t)dim >= plot->axes_count) return 0;
    return plot->axes[dim].log_scale;
}

void ea_viz_dim_bounds(const EaPlot *plot, int dim, double *out_min, double *out_max)
{
    if (!out_min || !out_max) return;
    if (!plot) {
        *out_min = 0.0;
        *out_max = 1.0;
        return;
    }
    if (dim >= 0 && (size_t)dim < plot->axes_count && plot->axes[dim].has_range) {
        *out_min = plot->axes[dim].min_val;
        *out_max = plot->axes[dim].max_val;
        return;
    }

    int is_log = ea_viz_dim_log_scale(plot, dim);
    double vmin = DBL_MAX;
    double vmax = -DBL_MAX;
    int found = 0;

    for (size_t si = 0; si < plot->series_count; ++si) {
        const EaSeries *s = plot->series[si];
        if (dim >= 0 && (size_t)dim >= s->dims) continue;
        for (size_t i = 0; i < s->count; ++i) {
            double v = ea_viz_series_coord(s, i, dim);
            if (!isfinite(v)) continue;
            if (is_log && v <= 0.0) continue;
            if (v < vmin) vmin = v;
            if (v > vmax) vmax = v;
            found = 1;
        }
        /* For histograms, expand X range by half a bin width and include 0 in Y */
        if (s->kind == EA_SERIES_HISTOGRAM && s->count > 0 && s->hist_bin_width > 0.0) {
            if (dim == 0 && found) {
                vmin -= 0.5 * s->hist_bin_width;
                vmax += 0.5 * s->hist_bin_width;
            } else if (dim == 1 && found && !is_log && vmin > 0.0) {
                vmin = 0.0;
            }
        }
        if ((s->kind == EA_SERIES_BAR || s->kind == EA_SERIES_STEM) && s->count > 0) {
            if (((s->dims == 1 && dim == 0) || (s->dims >= 2 && dim == 1)) && found && !is_log) {
                if (vmin > 0.0) vmin = 0.0;
                if (vmax < 0.0) vmax = 0.0;
            }
        }
    }

    if (!found) {
        *out_min = is_log ? 1.0 : 0.0;
        *out_max = is_log ? 10.0 : 1.0;
        return;
    }

    if (vmax - vmin < 1e-12 * (fabs(vmin) + fabs(vmax) + 1.0)) {
        if (is_log) {
            *out_min = vmin * 0.5;
            *out_max = vmax * 2.0;
        } else {
            double pad = (fabs(vmin) > 1e-9) ? fabs(vmin) * 0.1 : 1.0;
            *out_min = vmin - pad;
            *out_max = vmax + pad;
        }
    } else {
        *out_min = vmin;
        *out_max = vmax;
    }
}

/* ========================================================================= *
 * SERIES BUILDER & STYLING                                                  *
 * ========================================================================= */

EaSeries *ea_plot_add_series(EaPlot *plot, size_t dims, EaVizSeriesKind kind, const char *label)
{
    if (!plot || dims == 0) return NULL;

    if (plot->series_count >= plot->series_capacity) {
        size_t new_cap = plot->series_capacity ? plot->series_capacity * 2 : 8;
        EaSeries **arr = (EaSeries **)realloc(plot->series, new_cap * sizeof(EaSeries *));
        if (!arr) return NULL;
        plot->series = arr;
        plot->series_capacity = new_cap;
    }

    EaSeries *s = (EaSeries *)calloc(1, sizeof(EaSeries));
    if (!s) return NULL;

    char fallback[32];
    if (!label) {
        snprintf(fallback, sizeof(fallback), "Series %zu", plot->series_count + 1);
        label = fallback;
    }
    s->label = ea_viz_strdup(label);
    if (!s->label) {
        free(s);
        return NULL;
    }

    s->dims          = dims;
    s->kind          = kind;
    s->line_width    = 2.0;
    s->marker        = (kind == EA_SERIES_SCATTER || kind == EA_SERIES_LINE_MARKERS || kind == EA_SERIES_STEM)
                           ? EA_MARKER_CIRCLE : EA_MARKER_NONE;
    s->marker_radius = (kind == EA_SERIES_SCATTER) ? 4.5 : 3.5;
    s->opacity       = (kind == EA_SERIES_BAR || kind == EA_SERIES_HISTOGRAM) ? 0.85 : 0.92;
    s->dash          = EA_DASH_SOLID;
    s->has_custom_cmap = 0;
    s->cmap          = plot->cmap;
    s->wireframe     = (kind == EA_SERIES_SURFACE) ? 1 : 0;
    s->fill_area     = 0;

    snprintf(s->color, sizeof(s->color), "%s", ea_viz_default_palette(plot->series_count));
    plot->series[plot->series_count++] = s;
    return s;
}

int ea_series_reserve(EaSeries *s, size_t capacity)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (capacity <= s->capacity) return EA_VIZ_OK;
    if (capacity > SIZE_MAX / (s->dims * sizeof(double))) return EA_VIZ_ERR_ALLOC;

    double *buf = (double *)realloc(s->data, capacity * s->dims * sizeof(double));
    if (!buf) return EA_VIZ_ERR_ALLOC;
    s->data = buf;
    s->capacity = capacity;
    return EA_VIZ_OK;
}

int ea_series_push(EaSeries *s, const double *coords)
{
    if (!s || !coords) return EA_VIZ_ERR_NULL;
    if (s->count >= s->capacity) {
        size_t new_cap = s->capacity ? s->capacity * 2 : 32;
        int rc = ea_series_reserve(s, new_cap);
        if (rc != EA_VIZ_OK) return rc;
    }
    double *dst = s->data + s->count * s->dims;
    for (size_t d = 0; d < s->dims; ++d) {
        dst[d] = isfinite(coords[d]) ? coords[d] : NAN;
    }
    s->count++;
    return EA_VIZ_OK;
}

int ea_series_push_1d(EaSeries *s, double x)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (s->dims != 1) return EA_VIZ_ERR_DIM;
    return ea_series_push(s, &x);
}

int ea_series_push_2d(EaSeries *s, double x, double y)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (s->dims != 2) return EA_VIZ_ERR_DIM;
    double pt[2] = { x, y };
    return ea_series_push(s, pt);
}

int ea_series_push_3d(EaSeries *s, double x, double y, double z)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (s->dims != 3) return EA_VIZ_ERR_DIM;
    double pt[3] = { x, y, z };
    return ea_series_push(s, pt);
}

int ea_series_push_4d(EaSeries *s, double x, double y, double z, double w)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (s->dims != 4) return EA_VIZ_ERR_DIM;
    double pt[4] = { x, y, z, w };
    return ea_series_push(s, pt);
}

int ea_series_set_kind(EaSeries *s, EaVizSeriesKind kind)
{
    if (!s) return EA_VIZ_ERR_NULL;
    s->kind = kind;
    if ((kind == EA_SERIES_SCATTER || kind == EA_SERIES_LINE_MARKERS || kind == EA_SERIES_STEM)
        && s->marker == EA_MARKER_NONE) {
        s->marker = EA_MARKER_CIRCLE;
    }
    return EA_VIZ_OK;
}

int ea_series_set_color(EaSeries *s, const char *hex_color)
{
    if (!s || !hex_color) return EA_VIZ_ERR_NULL;
    snprintf(s->color, sizeof(s->color), "%s", hex_color);
    return EA_VIZ_OK;
}

int ea_series_set_line_width(EaSeries *s, double width)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (!isfinite(width) || width < 0.0) return EA_VIZ_ERR_RANGE;
    s->line_width = width;
    return EA_VIZ_OK;
}

int ea_series_set_marker(EaSeries *s, EaVizMarker marker, double radius)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (!isfinite(radius) || radius < 0.0) return EA_VIZ_ERR_RANGE;
    s->marker = marker;
    s->marker_radius = radius;
    return EA_VIZ_OK;
}

int ea_series_set_opacity(EaSeries *s, double opacity)
{
    if (!s) return EA_VIZ_ERR_NULL;
    if (!isfinite(opacity) || opacity < 0.0 || opacity > 1.0) return EA_VIZ_ERR_RANGE;
    s->opacity = opacity;
    return EA_VIZ_OK;
}

int ea_series_set_dash(EaSeries *s, EaVizDash dash)
{
    if (!s) return EA_VIZ_ERR_NULL;
    s->dash = dash;
    return EA_VIZ_OK;
}

int ea_series_set_colormap(EaSeries *s, EaVizColormap cmap)
{
    if (!s) return EA_VIZ_ERR_NULL;
    s->has_custom_cmap = 1;
    s->cmap = cmap;
    return EA_VIZ_OK;
}

int ea_series_set_wireframe(EaSeries *s, int enabled)
{
    if (!s) return EA_VIZ_ERR_NULL;
    s->wireframe = enabled ? 1 : 0;
    return EA_VIZ_OK;
}

int ea_series_set_fill_area(EaSeries *s, int enabled)
{
    if (!s) return EA_VIZ_ERR_NULL;
    s->fill_area = enabled ? 1 : 0;
    return EA_VIZ_OK;
}

size_t ea_series_dims(const EaSeries *s)
{
    return s ? s->dims : 0;
}

size_t ea_series_count(const EaSeries *s)
{
    return s ? s->count : 0;
}

/* ========================================================================= *
 * HISTOGRAM BUILDER (Freedman-Diaconis / Sturges Auto-Binning)              *
 * ========================================================================= */

static int cmp_double_asc(const void *a, const void *b)
{
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

static EaSeries *add_histogram_doubles(EaPlot *plot, const double *vals, size_t n,
                                       size_t n_bins, const char *label)
{
    if (!plot || !vals || n == 0) return NULL;

    double *finite_vals = (double *)malloc(n * sizeof(double));
    if (!finite_vals) return NULL;
    size_t nf = 0;
    for (size_t i = 0; i < n; ++i) {
        if (isfinite(vals[i])) finite_vals[nf++] = vals[i];
    }
    if (nf == 0) {
        free(finite_vals);
        return NULL;
    }

    qsort(finite_vals, nf, sizeof(double), cmp_double_asc);
    double vmin = finite_vals[0];
    double vmax = finite_vals[nf - 1];

    if (n_bins == 0) {
        /* Freedman-Diaconis with Sturges fallback */
        double q1 = finite_vals[nf / 4];
        double q3 = finite_vals[(3 * nf) / 4];
        double iqr = q3 - q1;
        size_t sturges = (size_t)ceil(log2((double)nf) + 1.0);
        if (sturges < 5) sturges = 5;
        if (iqr > 1e-12 && vmax > vmin) {
            double h = 2.0 * iqr / cbrt((double)nf);
            if (h > 1e-12) {
                double fd = ceil((vmax - vmin) / h);
                n_bins = (fd >= 5.0 && fd <= 100.0) ? (size_t)fd : sturges;
            } else {
                n_bins = sturges;
            }
        } else {
            n_bins = sturges;
        }
    }
    if (n_bins < 1) n_bins = 1;
    if (n_bins > 500) n_bins = 500;

    if (vmax <= vmin) {
        vmin -= 0.5;
        vmax += 0.5;
    }

    double bin_w = (vmax - vmin) / (double)n_bins;
    size_t *counts = (size_t *)calloc(n_bins, sizeof(size_t));
    if (!counts) {
        free(finite_vals);
        return NULL;
    }

    for (size_t i = 0; i < nf; ++i) {
        double pos = (finite_vals[i] - vmin) / bin_w;
        size_t b = (pos <= 0.0) ? 0 : (size_t)pos;
        if (b >= n_bins) b = n_bins - 1;
        counts[b]++;
    }
    free(finite_vals);

    EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_HISTOGRAM, label);
    if (!s) {
        free(counts);
        return NULL;
    }
    s->hist_bin_width = bin_w;
    if (ea_series_reserve(s, n_bins) != EA_VIZ_OK) {
        free(counts);
        return NULL;
    }
    for (size_t b = 0; b < n_bins; ++b) {
        double center = vmin + ((double)b + 0.5) * bin_w;
        ea_series_push_2d(s, center, (double)counts[b]);
    }
    free(counts);
    return s;
}

/* ========================================================================= *
 * RAW ARRAY INPUTS (Primitives, Records, N-D, Grids)                        *
 * ========================================================================= */

#define EALIB_IMPL_VIZ_PRIM(Suffix, ElemType) \
    EaSeries *EALIB_CAT(ea_plot_add_1d_, Suffix)( \
        EaPlot *plot, const ElemType *values, size_t n, const char *label) \
    { \
        if (!plot || !values || n == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 1, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, n) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < n; ++i) { \
            ea_series_push_1d(s, (double)values[i]); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_histogram_, Suffix)( \
        EaPlot *plot, const ElemType *values, size_t n, size_t n_bins, const char *label) \
    { \
        if (!plot || !values || n == 0) return NULL; \
        double *tmp = (double *)malloc(n * sizeof(double)); \
        if (!tmp) return NULL; \
        for (size_t i = 0; i < n; ++i) tmp[i] = (double)values[i]; \
        EaSeries *s = add_histogram_doubles(plot, tmp, n, n_bins, label); \
        free(tmp); \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_2d_, Suffix)( \
        EaPlot *plot, const ElemType *x, const ElemType *y, size_t n, const char *label) \
    { \
        if (!plot || !x || !y || n == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, n) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < n; ++i) { \
            ea_series_push_2d(s, (double)x[i], (double)y[i]); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_3d_, Suffix)( \
        EaPlot *plot, const ElemType *x, const ElemType *y, const ElemType *z, \
        size_t n, const char *label) \
    { \
        if (!plot || !x || !y || !z || n == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 3, EA_SERIES_SCATTER, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, n) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < n; ++i) { \
            ea_series_push_3d(s, (double)x[i], (double)y[i], (double)z[i]); \
        } \
        return s; \
    }

EALIB_IMPL_VIZ_PRIM(f64, double)
EALIB_IMPL_VIZ_PRIM(f32, float)
EALIB_IMPL_VIZ_PRIM(i32, int32_t)
EALIB_IMPL_VIZ_PRIM(i64, int64_t)
EALIB_IMPL_VIZ_PRIM(u32, uint32_t)
EALIB_IMPL_VIZ_PRIM(u64, uint64_t)

#undef EALIB_IMPL_VIZ_PRIM

#define EALIB_IMPL_VIZ_REC(Suffix, RecType) \
    EaSeries *EALIB_CAT(ea_plot_add_1d_, Suffix)( \
        EaPlot *plot, const RecType *records, size_t n, const char *label) \
    { \
        if (!plot || !records || n == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 1, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, n) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < n; ++i) { \
            ea_series_push_1d(s, (double)records[i].key); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_histogram_, Suffix)( \
        EaPlot *plot, const RecType *records, size_t n, size_t n_bins, const char *label) \
    { \
        if (!plot || !records || n == 0) return NULL; \
        double *tmp = (double *)malloc(n * sizeof(double)); \
        if (!tmp) return NULL; \
        for (size_t i = 0; i < n; ++i) tmp[i] = (double)records[i].key; \
        EaSeries *s = add_histogram_doubles(plot, tmp, n, n_bins, label); \
        free(tmp); \
        return s; \
    }

EALIB_IMPL_VIZ_REC(recf64, struct RecF64)
EALIB_IMPL_VIZ_REC(recf32, struct RecF32)
EALIB_IMPL_VIZ_REC(reci32, struct RecI32)
EALIB_IMPL_VIZ_REC(reci64, struct RecI64)
EALIB_IMPL_VIZ_REC(recu32, struct RecU32)
EALIB_IMPL_VIZ_REC(recu64, struct RecU64)

#undef EALIB_IMPL_VIZ_REC

EaSeries *ea_plot_add_nd_rows(EaPlot *plot, const double *data,
                              size_t n_points, size_t n_dims,
                              EaVizSeriesKind kind, const char *label)
{
    if (!plot || !data || n_points == 0 || n_dims == 0) return NULL;
    EaSeries *s = ea_plot_add_series(plot, n_dims, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, n_points) != EA_VIZ_OK) return NULL;
    for (size_t i = 0; i < n_points; ++i) {
        ea_series_push(s, data + i * n_dims);
    }
    return s;
}

EaSeries *ea_plot_add_nd_rows_f32(EaPlot *plot, const float *data,
                                  size_t n_points, size_t n_dims,
                                  EaVizSeriesKind kind, const char *label)
{
    if (!plot || !data || n_points == 0 || n_dims == 0) return NULL;
    EaSeries *s = ea_plot_add_series(plot, n_dims, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, n_points) != EA_VIZ_OK) return NULL;
    double *row = (double *)malloc(n_dims * sizeof(double));
    if (!row) return NULL;
    for (size_t i = 0; i < n_points; ++i) {
        for (size_t d = 0; d < n_dims; ++d) {
            row[d] = (double)data[i * n_dims + d];
        }
        ea_series_push(s, row);
    }
    free(row);
    return s;
}

EaSeries *ea_plot_add_nd_cols(EaPlot *plot, const double *const *cols,
                              size_t n_points, size_t n_dims,
                              EaVizSeriesKind kind, const char *label)
{
    if (!plot || !cols || n_points == 0 || n_dims == 0) return NULL;
    for (size_t d = 0; d < n_dims; ++d) {
        if (!cols[d]) return NULL;
    }
    EaSeries *s = ea_plot_add_series(plot, n_dims, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, n_points) != EA_VIZ_OK) return NULL;
    double *row = (double *)malloc(n_dims * sizeof(double));
    if (!row) return NULL;
    for (size_t i = 0; i < n_points; ++i) {
        for (size_t d = 0; d < n_dims; ++d) {
            row[d] = cols[d][i];
        }
        ea_series_push(s, row);
    }
    free(row);
    return s;
}

EaSeries *ea_plot_add_grid(EaPlot *plot,
                           const double *xs, size_t nx,
                           const double *ys, size_t ny,
                           const double *z_row_major,
                           EaVizSeriesKind kind, const char *label)
{
    if (!plot || !xs || !ys || !z_row_major || nx < 2 || ny < 2) return NULL;
    if (kind != EA_SERIES_SURFACE && kind != EA_SERIES_HEATMAP) {
        kind = EA_SERIES_SURFACE;
    }
    EaSeries *s = ea_plot_add_series(plot, 3, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, nx * ny) != EA_VIZ_OK) return NULL;
    s->grid_u = nx;
    s->grid_v = ny;
    for (size_t iy = 0; iy < ny; ++iy) {
        for (size_t ix = 0; ix < nx; ++ix) {
            ea_series_push_3d(s, xs[ix], ys[iy], z_row_major[iy * nx + ix]);
        }
    }
    return s;
}

EaSeries *ea_plot_add_mesh_nd(EaPlot *plot, const double *vertex_rows,
                              size_t nu, size_t nv, size_t n_dims,
                              const char *label)
{
    if (!plot || !vertex_rows || nu < 2 || nv < 2 || n_dims < 3) return NULL;
    EaSeries *s = ea_plot_add_series(plot, n_dims, EA_SERIES_SURFACE, label);
    if (!s) return NULL;
    size_t total = nu * nv;
    if (ea_series_reserve(s, total) != EA_VIZ_OK) return NULL;
    s->grid_u = nu;
    s->grid_v = nv;
    for (size_t i = 0; i < total; ++i) {
        ea_series_push(s, vertex_rows + i * n_dims);
    }
    return s;
}

/* ========================================================================= *
 * EALIB DYNAMIC TABLE INPUTS                                                *
 * ========================================================================= */

#define EALIB_IMPL_VIZ_DT_PRIM(Name) \
    EaSeries *EALIB_CAT(ea_plot_add_dt_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *T, const char *label) \
    { \
        if (!plot || !T || !T->table || T->num == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 1, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, T->num) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < T->num; ++i) { \
            ea_series_push_1d(s, (double)T->table[i]); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_dt_2d_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *Tx, \
        const struct EALIB_CAT(Name, _dt) *Ty, const char *label) \
    { \
        if (!plot || !Tx || !Ty || !Tx->table || !Ty->table) return NULL; \
        size_t n = (Tx->num < Ty->num) ? Tx->num : Ty->num; \
        if (n == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, n) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < n; ++i) { \
            ea_series_push_2d(s, (double)Tx->table[i], (double)Ty->table[i]); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_dt_histogram_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *T, size_t n_bins, const char *label) \
    { \
        if (!plot || !T || !T->table || T->num == 0) return NULL; \
        double *tmp = (double *)malloc(T->num * sizeof(double)); \
        if (!tmp) return NULL; \
        for (size_t i = 0; i < T->num; ++i) tmp[i] = (double)T->table[i]; \
        EaSeries *s = add_histogram_doubles(plot, tmp, T->num, n_bins, label); \
        free(tmp); \
        return s; \
    }

#define EALIB_IMPL_VIZ_DT_REC(Name) \
    EaSeries *EALIB_CAT(ea_plot_add_dt_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *T, const char *label) \
    { \
        if (!plot || !T || !T->table || T->num == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 1, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, T->num) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < T->num; ++i) { \
            ea_series_push_1d(s, (double)T->table[i].key); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_dt_2d_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *Tx, \
        const struct EALIB_CAT(Name, _dt) *Ty, const char *label) \
    { \
        if (!plot || !Tx || !Ty || !Tx->table || !Ty->table) return NULL; \
        size_t n = (Tx->num < Ty->num) ? Tx->num : Ty->num; \
        if (n == 0) return NULL; \
        EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_LINE, label); \
        if (!s) return NULL; \
        if (ea_series_reserve(s, n) != EA_VIZ_OK) return NULL; \
        for (size_t i = 0; i < n; ++i) { \
            ea_series_push_2d(s, (double)Tx->table[i].key, (double)Ty->table[i].key); \
        } \
        return s; \
    } \
    EaSeries *EALIB_CAT(ea_plot_add_dt_histogram_, Name)( \
        EaPlot *plot, const struct EALIB_CAT(Name, _dt) *T, size_t n_bins, const char *label) \
    { \
        if (!plot || !T || !T->table || T->num == 0) return NULL; \
        double *tmp = (double *)malloc(T->num * sizeof(double)); \
        if (!tmp) return NULL; \
        for (size_t i = 0; i < T->num; ++i) tmp[i] = (double)T->table[i].key; \
        EaSeries *s = add_histogram_doubles(plot, tmp, T->num, n_bins, label); \
        free(tmp); \
        return s; \
    }

EALIB_IMPL_VIZ_DT_PRIM(I32)
EALIB_IMPL_VIZ_DT_PRIM(I64)
EALIB_IMPL_VIZ_DT_PRIM(U32)
EALIB_IMPL_VIZ_DT_PRIM(U64)
EALIB_IMPL_VIZ_DT_PRIM(F32)
EALIB_IMPL_VIZ_DT_PRIM(F64)

EALIB_IMPL_VIZ_DT_REC(RecI32)
EALIB_IMPL_VIZ_DT_REC(RecI64)
EALIB_IMPL_VIZ_DT_REC(RecU32)
EALIB_IMPL_VIZ_DT_REC(RecU64)
EALIB_IMPL_VIZ_DT_REC(RecF32)
EALIB_IMPL_VIZ_DT_REC(RecF64)

#undef EALIB_IMPL_VIZ_DT_PRIM
#undef EALIB_IMPL_VIZ_DT_REC

/* ========================================================================= *
 * MATHEMATICAL CURVES, SURFACES & N-D FIELDS                                *
 * ========================================================================= */

EaSeries *ea_plot_add_func(EaPlot *plot, ea_func1d_fn f,
                           double x_min, double x_max, size_t samples,
                           const char *label)
{
    if (!plot || !f || samples < 2 || !isfinite(x_min) || !isfinite(x_max) || x_min >= x_max) {
        return NULL;
    }
    EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_LINE, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, samples) != EA_VIZ_OK) return NULL;
    double step = (x_max - x_min) / (double)(samples - 1);
    for (size_t i = 0; i < samples; ++i) {
        double x = (i == samples - 1) ? x_max : (x_min + (double)i * step);
        double y = f(x);
        ea_series_push_2d(s, x, y);
    }
    return s;
}

EaSeries *ea_plot_add_func_ctx(EaPlot *plot, ea_func1d_ctx_fn f, void *ctx,
                               double x_min, double x_max, size_t samples,
                               const char *label)
{
    if (!plot || !f || samples < 2 || !isfinite(x_min) || !isfinite(x_max) || x_min >= x_max) {
        return NULL;
    }
    EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_LINE, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, samples) != EA_VIZ_OK) return NULL;
    double step = (x_max - x_min) / (double)(samples - 1);
    for (size_t i = 0; i < samples; ++i) {
        double x = (i == samples - 1) ? x_max : (x_min + (double)i * step);
        double y = f(x, ctx);
        ea_series_push_2d(s, x, y);
    }
    return s;
}

EaSeries *ea_plot_add_parametric_2d(EaPlot *plot, ea_param2d_fn f, void *ctx,
                                    double t_min, double t_max, size_t samples,
                                    const char *label)
{
    if (!plot || !f || samples < 2 || !isfinite(t_min) || !isfinite(t_max) || t_min >= t_max) {
        return NULL;
    }
    EaSeries *s = ea_plot_add_series(plot, 2, EA_SERIES_LINE, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, samples) != EA_VIZ_OK) return NULL;
    double step = (t_max - t_min) / (double)(samples - 1);
    for (size_t i = 0; i < samples; ++i) {
        double t = (i == samples - 1) ? t_max : (t_min + (double)i * step);
        double x = NAN, y = NAN;
        f(t, &x, &y, ctx);
        ea_series_push_2d(s, x, y);
    }
    return s;
}

EaSeries *ea_plot_add_parametric_3d(EaPlot *plot, ea_param3d_fn f, void *ctx,
                                    double t_min, double t_max, size_t samples,
                                    const char *label)
{
    if (!plot || !f || samples < 2 || !isfinite(t_min) || !isfinite(t_max) || t_min >= t_max) {
        return NULL;
    }
    EaSeries *s = ea_plot_add_series(plot, 3, EA_SERIES_LINE, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, samples) != EA_VIZ_OK) return NULL;
    double step = (t_max - t_min) / (double)(samples - 1);
    for (size_t i = 0; i < samples; ++i) {
        double t = (i == samples - 1) ? t_max : (t_min + (double)i * step);
        double x = NAN, y = NAN, z = NAN;
        f(t, &x, &y, &z, ctx);
        ea_series_push_3d(s, x, y, z);
    }
    return s;
}

EaSeries *ea_plot_add_parametric_nd(EaPlot *plot, ea_param_nd_fn f, void *ctx,
                                    size_t dims, double t_min, double t_max,
                                    size_t samples, const char *label)
{
    if (!plot || !f || dims == 0 || samples < 2 || !isfinite(t_min) || !isfinite(t_max) || t_min >= t_max) {
        return NULL;
    }
    EaSeries *s = ea_plot_add_series(plot, dims, EA_SERIES_LINE, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, samples) != EA_VIZ_OK) return NULL;
    double *buf = (double *)malloc(dims * sizeof(double));
    if (!buf) return NULL;
    double step = (t_max - t_min) / (double)(samples - 1);
    for (size_t i = 0; i < samples; ++i) {
        double t = (i == samples - 1) ? t_max : (t_min + (double)i * step);
        for (size_t d = 0; d < dims; ++d) buf[d] = NAN;
        f(t, buf, dims, ctx);
        ea_series_push(s, buf);
    }
    free(buf);
    return s;
}

static EaSeries *add_2d_func_grid(EaPlot *plot, ea_func2d_ctx_fn f, void *ctx,
                                  double x_min, double x_max, size_t nx,
                                  double y_min, double y_max, size_t ny,
                                  EaVizSeriesKind kind, const char *label)
{
    if (!plot || !f || nx < 2 || ny < 2) return NULL;
    if (!isfinite(x_min) || !isfinite(x_max) || x_min >= x_max) return NULL;
    if (!isfinite(y_min) || !isfinite(y_max) || y_min >= y_max) return NULL;

    EaSeries *s = ea_plot_add_series(plot, 3, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, nx * ny) != EA_VIZ_OK) return NULL;
    s->grid_u = nx;
    s->grid_v = ny;

    double dx = (x_max - x_min) / (double)(nx - 1);
    double dy = (y_max - y_min) / (double)(ny - 1);
    for (size_t iy = 0; iy < ny; ++iy) {
        double y = (iy == ny - 1) ? y_max : (y_min + (double)iy * dy);
        for (size_t ix = 0; ix < nx; ++ix) {
            double x = (ix == nx - 1) ? x_max : (x_min + (double)ix * dx);
            double z = f(x, y, ctx);
            ea_series_push_3d(s, x, y, z);
        }
    }
    return s;
}

EaSeries *ea_plot_add_surface(EaPlot *plot, ea_func2d_ctx_fn f, void *ctx,
                              double x_min, double x_max, size_t nx,
                              double y_min, double y_max, size_t ny,
                              const char *label)
{
    return add_2d_func_grid(plot, f, ctx, x_min, x_max, nx, y_min, y_max, ny,
                            EA_SERIES_SURFACE, label);
}

EaSeries *ea_plot_add_heatmap_func(EaPlot *plot, ea_func2d_ctx_fn f, void *ctx,
                                   double x_min, double x_max, size_t nx,
                                   double y_min, double y_max, size_t ny,
                                   const char *label)
{
    return add_2d_func_grid(plot, f, ctx, x_min, x_max, nx, y_min, y_max, ny,
                            EA_SERIES_HEATMAP, label);
}

EaSeries *ea_plot_add_parametric_surface_nd(EaPlot *plot, ea_surface_nd_fn f, void *ctx,
                                            size_t dims,
                                            double u_min, double u_max, size_t nu,
                                            double v_min, double v_max, size_t nv,
                                            const char *label)
{
    if (!plot || !f || dims < 3 || nu < 2 || nv < 2) return NULL;
    if (!isfinite(u_min) || !isfinite(u_max) || u_min >= u_max) return NULL;
    if (!isfinite(v_min) || !isfinite(v_max) || v_min >= v_max) return NULL;

    EaSeries *s = ea_plot_add_series(plot, dims, EA_SERIES_SURFACE, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, nu * nv) != EA_VIZ_OK) return NULL;
    s->grid_u = nu;
    s->grid_v = nv;

    double *buf = (double *)malloc(dims * sizeof(double));
    if (!buf) return NULL;
    double du = (u_max - u_min) / (double)(nu - 1);
    double dv = (v_max - v_min) / (double)(nv - 1);
    for (size_t iv = 0; iv < nv; ++iv) {
        double v = (iv == nv - 1) ? v_max : (v_min + (double)iv * dv);
        for (size_t iu = 0; iu < nu; ++iu) {
            double u = (iu == nu - 1) ? u_max : (u_min + (double)iu * du);
            for (size_t d = 0; d < dims; ++d) buf[d] = NAN;
            f(u, v, buf, dims, ctx);
            ea_series_push(s, buf);
        }
    }
    free(buf);
    return s;
}

static size_t compute_tensor_total(size_t in_dims, const double *mins,
                                   const double *maxs, const size_t *counts)
{
    size_t total = 1;
    for (size_t d = 0; d < in_dims; ++d) {
        if (counts[d] == 0) return 0;
        if (!isfinite(mins[d]) || !isfinite(maxs[d]) || mins[d] > maxs[d]) return 0;
        if (total > (size_t)2000000 / counts[d]) return 0; /* safety cap */
        total *= counts[d];
    }
    return total;
}

EaSeries *ea_plot_add_scalar_field_nd(EaPlot *plot, ea_scalar_field_nd_fn f, void *ctx,
                                      size_t in_dims,
                                      const double *mins, const double *maxs,
                                      const size_t *counts, const char *label)
{
    if (!plot || !f || in_dims == 0 || !mins || !maxs || !counts) return NULL;
    size_t total = compute_tensor_total(in_dims, mins, maxs, counts);
    if (total == 0) return NULL;

    EaVizSeriesKind kind = (in_dims == 1) ? EA_SERIES_LINE : EA_SERIES_SCATTER;
    EaSeries *s = ea_plot_add_series(plot, in_dims + 1, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, total) != EA_VIZ_OK) return NULL;

    size_t *idx   = (size_t *)calloc(in_dims, sizeof(size_t));
    double *coord = (double *)malloc((in_dims + 1) * sizeof(double));
    if (!idx || !coord) {
        free(idx);
        free(coord);
        return NULL;
    }

    for (size_t n = 0; n < total; ++n) {
        for (size_t d = 0; d < in_dims; ++d) {
            if (counts[d] == 1) {
                coord[d] = mins[d];
            } else {
                double frac = (double)idx[d] / (double)(counts[d] - 1);
                coord[d] = mins[d] + frac * (maxs[d] - mins[d]);
            }
        }
        coord[in_dims] = f(coord, in_dims, ctx);
        ea_series_push(s, coord);

        /* Increment odometer */
        for (size_t d = in_dims; d-- > 0; ) {
            idx[d]++;
            if (idx[d] < counts[d]) break;
            idx[d] = 0;
        }
    }

    if (in_dims == 2 && counts[0] >= 2 && counts[1] >= 2) {
        s->grid_u = counts[1];
        s->grid_v = counts[0];
    }

    free(idx);
    free(coord);
    return s;
}

EaSeries *ea_plot_add_map_nd(EaPlot *plot, ea_map_nd_fn f, void *ctx,
                             size_t in_dims, size_t out_dims,
                             const double *mins, const double *maxs,
                             const size_t *counts, const char *label)
{
    if (!plot || !f || in_dims == 0 || out_dims == 0 || !mins || !maxs || !counts) return NULL;
    size_t total = compute_tensor_total(in_dims, mins, maxs, counts);
    if (total == 0) return NULL;

    EaVizSeriesKind kind = (in_dims == 1) ? EA_SERIES_LINE : EA_SERIES_SCATTER;
    EaSeries *s = ea_plot_add_series(plot, out_dims, kind, label);
    if (!s) return NULL;
    if (ea_series_reserve(s, total) != EA_VIZ_OK) return NULL;

    size_t *idx = (size_t *)calloc(in_dims, sizeof(size_t));
    double *in  = (double *)malloc(in_dims * sizeof(double));
    double *out = (double *)malloc(out_dims * sizeof(double));
    if (!idx || !in || !out) {
        free(idx);
        free(in);
        free(out);
        return NULL;
    }

    for (size_t n = 0; n < total; ++n) {
        for (size_t d = 0; d < in_dims; ++d) {
            if (counts[d] == 1) {
                in[d] = mins[d];
            } else {
                double frac = (double)idx[d] / (double)(counts[d] - 1);
                in[d] = mins[d] + frac * (maxs[d] - mins[d]);
            }
        }
        for (size_t d = 0; d < out_dims; ++d) out[d] = NAN;
        f(in, in_dims, out, out_dims, ctx);
        ea_series_push(s, out);

        for (size_t d = in_dims; d-- > 0; ) {
            idx[d]++;
            if (idx[d] < counts[d]) break;
            idx[d] = 0;
        }
    }

    free(idx);
    free(in);
    free(out);
    return s;
}

/* ========================================================================= *
 * PURE-C PCA (Cyclic Jacobi Eigensolver for Arbitrary N-D Data)             *
 * ========================================================================= */

void ea_viz_pca_free(EaPcaResult *pca)
{
    if (!pca) return;
    free(pca->projected);
    free(pca->series_offsets);
    memset(pca, 0, sizeof(*pca));
}

int ea_viz_compute_pca(const EaPlot *plot, int out_dims, int standardize, EaPcaResult *out)
{
    if (!plot || !out) return EA_VIZ_ERR_NULL;
    memset(out, 0, sizeof(*out));

    if (out_dims < 2) out_dims = 2;
    if (out_dims > 3) out_dims = 3;

    size_t D = ea_plot_max_dims(plot);
    if (D == 0 || plot->series_count == 0) return EA_VIZ_ERR_EMPTY;

    size_t total = 0;
    for (size_t si = 0; si < plot->series_count; ++si) {
        total += plot->series[si]->count;
    }
    if (total == 0) return EA_VIZ_ERR_EMPTY;

    out->series_offsets = (size_t *)calloc(plot->series_count, sizeof(size_t));
    out->projected      = (double *)calloc(total * (size_t)out_dims, sizeof(double));
    if (!out->series_offsets || !out->projected) {
        ea_viz_pca_free(out);
        return EA_VIZ_ERR_ALLOC;
    }
    out->total_points = total;
    out->out_dims     = (size_t)out_dims;
    out->in_dims      = D;

    /* Compute mean and std per dimension over finite entries */
    double *mean  = (double *)calloc(D, sizeof(double));
    double *scale = (double *)calloc(D, sizeof(double));
    size_t *cnt   = (size_t *)calloc(D, sizeof(size_t));
    double *cov   = (double *)calloc(D * D, sizeof(double));
    double *vec   = (double *)calloc(D * D, sizeof(double));
    double *tmp_x = (double *)calloc(D, sizeof(double));
    if (!mean || !scale || !cnt || !cov || !vec || !tmp_x) {
        free(mean); free(scale); free(cnt); free(cov); free(vec); free(tmp_x);
        ea_viz_pca_free(out);
        return EA_VIZ_ERR_ALLOC;
    }

    size_t off = 0;
    for (size_t si = 0; si < plot->series_count; ++si) {
        out->series_offsets[si] = off;
        const EaSeries *s = plot->series[si];
        for (size_t i = 0; i < s->count; ++i) {
            for (size_t d = 0; d < D; ++d) {
                double v = ea_viz_series_coord(s, i, (int)d);
                if (isfinite(v)) {
                    mean[d] += v;
                    cnt[d]++;
                }
            }
        }
        off += s->count;
    }
    for (size_t d = 0; d < D; ++d) {
        mean[d] = (cnt[d] > 0) ? (mean[d] / (double)cnt[d]) : 0.0;
    }

    for (size_t si = 0; si < plot->series_count; ++si) {
        const EaSeries *s = plot->series[si];
        for (size_t i = 0; i < s->count; ++i) {
            for (size_t d = 0; d < D; ++d) {
                double v = ea_viz_series_coord(s, i, (int)d);
                if (isfinite(v)) {
                    double diff = v - mean[d];
                    scale[d] += diff * diff;
                }
            }
        }
    }
    for (size_t d = 0; d < D; ++d) {
        double var = (cnt[d] > 1) ? (scale[d] / (double)(cnt[d] - 1)) : 0.0;
        double sd = sqrt(var);
        scale[d] = (standardize && sd > 1e-12) ? sd : 1.0;
    }

    /* Accumulate symmetric covariance matrix */
    size_t valid_rows = 0;
    for (size_t si = 0; si < plot->series_count; ++si) {
        const EaSeries *s = plot->series[si];
        for (size_t i = 0; i < s->count; ++i) {
            int row_ok = 1;
            for (size_t d = 0; d < D; ++d) {
                double v = ea_viz_series_coord(s, i, (int)d);
                if (!isfinite(v)) { row_ok = 0; break; }
                tmp_x[d] = (v - mean[d]) / scale[d];
            }
            if (!row_ok) continue;
            valid_rows++;
            for (size_t a = 0; a < D; ++a) {
                for (size_t b = a; b < D; ++b) {
                    cov[a * D + b] += tmp_x[a] * tmp_x[b];
                }
            }
        }
    }
    double denom = (valid_rows > 1) ? (double)(valid_rows - 1) : 1.0;
    for (size_t a = 0; a < D; ++a) {
        for (size_t b = a; b < D; ++b) {
            cov[a * D + b] /= denom;
            cov[b * D + a] = cov[a * D + b];
        }
        vec[a * D + a] = 1.0;
    }

    /* Cyclic Jacobi eigendecomposition of symmetric D x D matrix */
    const int max_sweeps = 64;
    for (int sweep = 0; sweep < max_sweeps; ++sweep) {
        double off_norm = 0.0;
        for (size_t p = 0; p < D; ++p) {
            for (size_t q = p + 1; q < D; ++q) {
                off_norm += fabs(cov[p * D + q]);
            }
        }
        if (off_norm < 1e-12) break;

        for (size_t p = 0; p < D; ++p) {
            for (size_t q = p + 1; q < D; ++q) {
                double apq = cov[p * D + q];
                if (fabs(apq) < 1e-15) continue;
                double app = cov[p * D + p];
                double aqq = cov[q * D + q];
                double tau = (aqq - app) / (2.0 * apq);
                double t = (tau >= 0.0)
                    ? (1.0 / (tau + sqrt(1.0 + tau * tau)))
                    : (-1.0 / (-tau + sqrt(1.0 + tau * tau)));
                double c = 1.0 / sqrt(1.0 + t * t);
                double s_rot = t * c;

                cov[p * D + p] = app - t * apq;
                cov[q * D + q] = aqq + t * apq;
                cov[p * D + q] = 0.0;
                cov[q * D + p] = 0.0;

                for (size_t k = 0; k < D; ++k) {
                    if (k == p || k == q) continue;
                    double akp = cov[k * D + p];
                    double akq = cov[k * D + q];
                    cov[k * D + p] = c * akp - s_rot * akq;
                    cov[p * D + k] = cov[k * D + p];
                    cov[k * D + q] = s_rot * akp + c * akq;
                    cov[q * D + k] = cov[k * D + q];
                }
                for (size_t k = 0; k < D; ++k) {
                    double vkp = vec[k * D + p];
                    double vkq = vec[k * D + q];
                    vec[k * D + p] = c * vkp - s_rot * vkq;
                    vec[k * D + q] = s_rot * vkp + c * vkq;
                }
            }
        }
    }

    /* Sort eigenvalues descending */
    size_t *order = (size_t *)malloc(D * sizeof(size_t));
    if (!order) {
        free(mean); free(scale); free(cnt); free(cov); free(vec); free(tmp_x);
        ea_viz_pca_free(out);
        return EA_VIZ_ERR_ALLOC;
    }
    double total_var = 0.0;
    for (size_t d = 0; d < D; ++d) {
        order[d] = d;
        if (cov[d * D + d] > 0.0) total_var += cov[d * D + d];
    }
    for (size_t i = 0; i < D; ++i) {
        size_t best = i;
        for (size_t j = i + 1; j < D; ++j) {
            if (cov[order[j] * D + order[j]] > cov[order[best] * D + order[best]]) {
                best = j;
            }
        }
        size_t sw = order[i];
        order[i] = order[best];
        order[best] = sw;
    }

    for (size_t k = 0; k < (size_t)out_dims; ++k) {
        if (k < D && total_var > 1e-15) {
            double ev = cov[order[k] * D + order[k]];
            out->variance_ratio[k] = (ev > 0.0) ? (ev / total_var) : 0.0;
        } else {
            out->variance_ratio[k] = 0.0;
        }
    }

    /* Project all points onto top out_dims principal axes */
    size_t row_idx = 0;
    for (size_t si = 0; si < plot->series_count; ++si) {
        const EaSeries *s = plot->series[si];
        for (size_t i = 0; i < s->count; ++i) {
            int row_ok = 1;
            for (size_t d = 0; d < D; ++d) {
                double v = ea_viz_series_coord(s, i, (int)d);
                if (!isfinite(v)) { row_ok = 0; break; }
                tmp_x[d] = (v - mean[d]) / scale[d];
            }
            for (size_t k = 0; k < (size_t)out_dims; ++k) {
                if (!row_ok) {
                    out->projected[row_idx * (size_t)out_dims + k] = NAN;
                } else if (k >= D) {
                    out->projected[row_idx * (size_t)out_dims + k] = 0.0;
                } else {
                    size_t col = order[k];
                    double dot = 0.0;
                    for (size_t d = 0; d < D; ++d) {
                        dot += tmp_x[d] * vec[d * D + col];
                    }
                    out->projected[row_idx * (size_t)out_dims + k] = dot;
                }
            }
            row_idx++;
        }
    }

    free(order);
    free(mean);
    free(scale);
    free(cnt);
    free(cov);
    free(vec);
    free(tmp_x);
    return EA_VIZ_OK;
}

/* ========================================================================= *
 * CSV DATA EXPORT                                                           *
 * ========================================================================= */

static void write_csv_field(FILE *fp, const char *s)
{
    if (!s) return;
    int need_quote = 0;
    for (const char *p = s; *p; ++p) {
        if (*p == ',' || *p == '"' || *p == '\n' || *p == '\r') {
            need_quote = 1;
            break;
        }
    }
    if (!need_quote) {
        fputs(s, fp);
        return;
    }
    fputc('"', fp);
    for (const char *p = s; *p; ++p) {
        if (*p == '"') fputs("\"\"", fp);
        else fputc(*p, fp);
    }
    fputc('"', fp);
}

int ea_plot_save_csv(const EaPlot *plot, const char *filepath)
{
    if (!plot || !filepath) return EA_VIZ_ERR_NULL;
    if (plot->series_count == 0) return EA_VIZ_ERR_EMPTY;

    FILE *fp = fopen(filepath, "wb");
    if (!fp) return EA_VIZ_ERR_IO;

    size_t max_d = ea_plot_max_dims(plot);
    fputs("series,point_index", fp);
    char label_buf[64];
    for (size_t d = 0; d < max_d; ++d) {
        fputc(',', fp);
        write_csv_field(fp, ea_viz_dim_label(plot, (int)d, label_buf, sizeof(label_buf)));
    }
    fputc('\n', fp);

    for (size_t si = 0; si < plot->series_count; ++si) {
        const EaSeries *s = plot->series[si];
        for (size_t i = 0; i < s->count; ++i) {
            write_csv_field(fp, s->label ? s->label : "");
            fprintf(fp, ",%zu", i);
            for (size_t d = 0; d < max_d; ++d) {
                fputc(',', fp);
                if (d < s->dims) {
                    double v = s->data[i * s->dims + d];
                    if (isfinite(v)) fprintf(fp, "%.12g", v);
                }
            }
            fputc('\n', fp);
        }
    }

    int err = ferror(fp);
    if (fclose(fp) != 0 || err) return EA_VIZ_ERR_IO;
    return EA_VIZ_OK;
}
