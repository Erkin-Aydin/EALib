/*
 * viz_svg.c - standalone pure-C vector SVG backend for the EALib visualization
 *             library.
 *
 * Public entry point: ea_plot_save_svg().
 *
 * Supports every resolved view mode (1D, 2D, 3D, parallel coordinates, scatter
 * plot matrix and PCA).  Only standard C11 headers plus <math.h> are used.
 *
 * Structured grids (EA_SERIES_SURFACE / EA_SERIES_HEATMAP) are indexed
 * row-major: point (iu, iv) lives at row iv * grid_u + iu.
 */

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "viz.h"
#include "viz_internal.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SVG_FONT "Helvetica, Arial, 'Segoe UI', sans-serif"

/* ========================================================================= *
 * THEMES                                                                    *
 * ========================================================================= */

typedef struct {
    const char *bg;
    const char *panel;
    const char *text;
    const char *text2;
    const char *grid;
    const char *axis;
    const char *border;
    const char *wire;
} Theme;

static const Theme TH_LIGHT = {
    "#ffffff", "#f8fafc", "#0f172a", "#475569",
    "#e2e8f0", "#64748b", "#cbd5e1", "#0f172a"
};

static const Theme TH_DARK = {
    "#0b1220", "#111a2e", "#e2e8f0", "#94a3b8",
    "#1e293b", "#64748b", "#334155", "#e2e8f0"
};

/* ========================================================================= *
 * CONTEXT & BASIC TYPES                                                     *
 * ========================================================================= */

typedef struct {
    double x, y, w, h;
} Box;

typedef struct {
    FILE *fp;
    const EaPlot *plot;
    const Theme *th;
    double W, H;
    EaVizViewMode view;
    int xd, yd, zd, cd, sd, od;
    int synthetic;          /* plot is a temporary PCA projection */
    int n_ovr;              /* number of overridden dimension labels */
    char ovr[8][96];
    int clip_id;
    int grad_id;
    int err;
} Ctx;

typedef struct {
    double lo, hi, minpos;
    size_t n;
} Range;

typedef struct {
    double lo, hi;          /* in transformed space (log10 when log != 0) */
    int log;
    double ticks[40];       /* in transformed space */
    int nt;
} Axis;

typedef struct {
    int on;
    Axis ax;
} Chan;

typedef struct {
    int on;
    Axis ax;
    char label[96];
} CBar;

typedef struct {
    CBar cb;
    Chan sz;
    Chan op;
} Vis;

typedef struct {
    Box plot;
    double rx;              /* x of right-hand legend/colorbar panel */
} Layout;

#define SIMPLE_ISFINITE(v) isfinite(v)

static int has_chan(int d)
{
    return d >= 0 || d == EA_CHAN_INDEX;
}

static double F(double v)
{
    if (!SIMPLE_ISFINITE(v)) return 0.0;
    if (v > 1e7) return 1e7;
    if (v < -1e7) return -1e7;
    return v;
}

static double clampd(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static double coord(const EaSeries *s, size_t i, int dim)
{
    if (i >= s->count) return NAN;
    if (dim == EA_CHAN_INDEX) return (double)i;
    if (dim < 0 || (size_t)dim >= s->dims || s->data == NULL) return NAN;
    return s->data[i * s->dims + (size_t)dim];
}

static const char *dlabel(const Ctx *c, int dim, char *buf, size_t n)
{
    const char *l;
    if (dim == EA_CHAN_INDEX) return "index";
    if (c->synthetic && dim >= 0 && dim < c->n_ovr) return c->ovr[dim];
    if (dim < 0) return "";
    l = ea_viz_dim_label(c->plot, dim, buf, n);
    return l ? l : "";
}

static int is_log(const Ctx *c, int dim)
{
    if (c->synthetic || dim < 0) return 0;
    return ea_viz_dim_log_scale(c->plot, dim) != 0;
}

static int custom_range(const Ctx *c, int dim, double *lo, double *hi)
{
    const EaAxisConfig *a;
    if (c->synthetic || dim < 0 || c->plot->axes == NULL) return 0;
    if ((size_t)dim >= c->plot->axes_count) return 0;
    a = &c->plot->axes[dim];
    if (!a->has_range) return 0;
    if (!SIMPLE_ISFINITE(a->min_val) || !SIMPLE_ISFINITE(a->max_val)) return 0;
    if (!(a->max_val > a->min_val)) return 0;
    *lo = a->min_val;
    *hi = a->max_val;
    return 1;
}

/* ========================================================================= *
 * SERIES STYLE ACCESSORS                                                    *
 * ========================================================================= */

static const char *series_color(const EaSeries *s, size_t idx)
{
    if (s->color[0] != '\0') return s->color;
    return ea_viz_default_palette(idx);
}

static EaVizColormap series_cmap(const Ctx *c, const EaSeries *s)
{
    return s->has_custom_cmap ? s->cmap : c->plot->cmap;
}

static double s_lw(const EaSeries *s)
{
    if (SIMPLE_ISFINITE(s->line_width) && s->line_width > 0.0) return fmin(s->line_width, 20.0);
    return 1.8;
}

static double s_op(const EaSeries *s)
{
    if (SIMPLE_ISFINITE(s->opacity) && s->opacity > 0.0) return fmin(s->opacity, 1.0);
    return 1.0;
}

static double s_mr(const EaSeries *s, double def)
{
    if (SIMPLE_ISFINITE(s->marker_radius) && s->marker_radius > 0.0) return fmin(s->marker_radius, 30.0);
    return def;
}

static const char *series_label(const EaSeries *s, size_t idx, char *buf, size_t n)
{
    if (s->label != NULL && s->label[0] != '\0') return s->label;
    snprintf(buf, n, "Series %zu", idx + 1);
    return buf;
}

/* Truncate a UTF-8 string to at most maxc code points (adds an ellipsis). */
static void trunc_label(const char *s, size_t maxc, char *out, size_t outsz)
{
    size_t cp = 0, i = 0, o = 0;
    int cut = 0;
    if (outsz == 0) return;
    if (s == NULL) s = "";
    while (s[i] != '\0') {
        size_t start = i;
        i++;
        while (((unsigned char)s[i] & 0xC0u) == 0x80u) i++;
        if (cp >= maxc) { cut = 1; break; }
        if (o + (i - start) + 4 >= outsz) { cut = 1; break; }
        memcpy(out + o, s + start, i - start);
        o += i - start;
        cp++;
    }
    if (cut && o + 4 < outsz) {
        out[o++] = (char)0xE2; out[o++] = (char)0x80; out[o++] = (char)0xA6;
    }
    out[o] = '\0';
}

static int hex_nibble(char ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static EaRGB parse_color(const char *s)
{
    EaRGB rgb = {120, 120, 120};
    int v[6], k, n = 0;
    if (s == NULL || s[0] != '#') return rgb;
    for (k = 0; k < 6 && s[1 + k] != '\0'; k++) {
        v[k] = hex_nibble(s[1 + k]);
        if (v[k] < 0) return rgb;
        n++;
    }
    if (n == 6 && s[7] == '\0') {
        rgb.r = (uint8_t)(v[0] * 16 + v[1]);
        rgb.g = (uint8_t)(v[2] * 16 + v[3]);
        rgb.b = (uint8_t)(v[4] * 16 + v[5]);
    } else if (n == 3 && s[4] == '\0') {
        rgb.r = (uint8_t)(v[0] * 17);
        rgb.g = (uint8_t)(v[1] * 17);
        rgb.b = (uint8_t)(v[2] * 17);
    }
    return rgb;
}

/* ========================================================================= *
 * RANGES & AXES                                                             *
 * ========================================================================= */

static void r_init(Range *r)
{
    r->lo = 0.0; r->hi = 0.0; r->minpos = 0.0; r->n = 0;
}

static void r_add(Range *r, double v)
{
    if (!SIMPLE_ISFINITE(v)) return;
    if (r->n == 0 || v < r->lo) r->lo = v;
    if (r->n == 0 || v > r->hi) r->hi = v;
    if (v > 0.0 && (r->minpos <= 0.0 || v < r->minpos)) r->minpos = v;
    r->n++;
}

static void dim_range(const Ctx *c, int dim, Range *r)
{
    size_t k, i;
    r_init(r);
    if (dim == EA_CHAN_INDEX) {
        size_t mx = 0;
        for (k = 0; k < c->plot->series_count; k++)
            if (c->plot->series[k]->count > mx) mx = c->plot->series[k]->count;
        if (mx > 0) { r_add(r, 0.0); r_add(r, (double)(mx - 1)); }
        return;
    }
    if (dim < 0) return;
    for (k = 0; k < c->plot->series_count; k++) {
        const EaSeries *s = c->plot->series[k];
        if ((size_t)dim >= s->dims || s->data == NULL) continue;
        for (i = 0; i < s->count; i++) r_add(r, s->data[i * s->dims + (size_t)dim]);
    }
}

static void axis_uniform_ticks(Axis *a)
{
    int k;
    a->nt = 5;
    for (k = 0; k < 5; k++) a->ticks[k] = a->lo + (a->hi - a->lo) * (double)k / 4.0;
}

static void axis_build(const Ctx *c, int dim, const Range *r, int allow_log,
                       int incl_zero, double pad, int max_ticks, Axis *a)
{
    double lo = 0.0, hi = 1.0, clo, chi;
    int fixed = 0, have = (r != NULL && r->n > 0);
    EaTickList tl;
    int k;

    memset(a, 0, sizeof *a);
    if (max_ticks < 2) max_ticks = 2;
    if (max_ticks > 20) max_ticks = 20;
    if (custom_range(c, dim, &clo, &chi)) { lo = clo; hi = chi; fixed = 1; }
    else if (have) { lo = r->lo; hi = r->hi; }

    if (allow_log && is_log(c, dim)) {
        double pl = 0.0;
        if (fixed) pl = (lo > 0.0) ? lo : ((have && r->minpos > 0.0) ? r->minpos : 0.0);
        else if (have) pl = r->minpos;
        if (pl > 0.0 && hi > pl) {
            double l0 = log10(pl), l1 = log10(hi);
            int e0, e1, step, ne;
            if (!fixed) { l0 = floor(l0); l1 = ceil(l1); }
            if (!(l1 > l0)) l1 = l0 + 1.0;
            a->log = 1; a->lo = l0; a->hi = l1;
            e0 = (int)ceil(l0 - 1e-9);
            e1 = (int)floor(l1 + 1e-9);
            ne = e1 - e0 + 1;
            step = 1;
            if (ne > max_ticks) step = (ne + max_ticks - 1) / max_ticks;
            for (k = e0; k <= e1 && a->nt < 40; k += step) a->ticks[a->nt++] = (double)k;
            if (a->nt == 0) axis_uniform_ticks(a);
            return;
        }
    }

    if (incl_zero && !fixed) {
        if (lo > 0.0) lo = 0.0;
        if (hi < 0.0) hi = 0.0;
    }
    if (!(hi > lo)) {
        double pad_abs = fabs(lo) * 0.5;
        if (!(pad_abs > 0.0)) pad_abs = 1.0;
        hi = lo + pad_abs;
        lo = lo - pad_abs;
    } else if (!fixed && pad > 0.0) {
        double p = (hi - lo) * pad;
        if (!(incl_zero && lo == 0.0)) lo -= p;
        if (!(incl_zero && hi == 0.0)) hi += p;
    }

    memset(&tl, 0, sizeof tl);
    ea_viz_nice_ticks(lo, hi, max_ticks, &tl);
    if (tl.count >= 2 && SIMPLE_ISFINITE(tl.nice_min) && SIMPLE_ISFINITE(tl.nice_max) &&
        tl.nice_max > tl.nice_min) {
        double eps;
        if (!fixed) { lo = tl.nice_min; hi = tl.nice_max; }
        eps = (hi - lo) * 1e-9;
        for (k = 0; k < (int)tl.count && k < 32 && a->nt < 40; k++)
            if (tl.ticks[k] >= lo - eps && tl.ticks[k] <= hi + eps) a->ticks[a->nt++] = tl.ticks[k];
        a->lo = lo; a->hi = hi;
        if (a->nt < 2) axis_uniform_ticks(a);
    } else {
        a->lo = lo; a->hi = hi;
        axis_uniform_ticks(a);
    }
}

static double afrac(const Axis *a, double v)
{
    if (!SIMPLE_ISFINITE(v)) return NAN;
    if (a->log) {
        if (v <= 0.0) return NAN;
        v = log10(v);
    }
    if (!(a->hi > a->lo)) return 0.5;
    return (v - a->lo) / (a->hi - a->lo);
}

static void tick_text(const Axis *a, double t, char *buf, size_t n)
{
    ea_viz_format_tick(a->log ? pow(10.0, t) : t, buf, n);
}

static double mapx(const Box *b, const Axis *a, double v)
{
    double f = afrac(a, v);
    return SIMPLE_ISFINITE(f) ? b->x + f * b->w : NAN;
}

static double mapy(const Box *b, const Axis *a, double v)
{
    double f = afrac(a, v);
    return SIMPLE_ISFINITE(f) ? b->y + (1.0 - f) * b->h : NAN;
}

/* ========================================================================= *
 * VISUAL CHANNELS (color / size / opacity)                                  *
 * ========================================================================= */

static int is_grid_kind(const EaSeries *s)
{
    return s->kind == EA_SERIES_HEATMAP || s->kind == EA_SERIES_SURFACE;
}

static int grid_valid(const EaSeries *s)
{
    return is_grid_kind(s) && s->grid_u > 0 && s->grid_v > 0 &&
           s->grid_u * s->grid_v == s->count;
}

static int value_dim(const Ctx *c, const EaSeries *s)
{
    if (has_chan(c->cd) && (c->cd == EA_CHAN_INDEX || (size_t)c->cd < s->dims)) return c->cd;
    if (c->zd >= 0 && (size_t)c->zd < s->dims) return c->zd;
    if (s->dims >= 3) return 2;
    return EA_CHAN_NONE;
}

static double cval(const Ctx *c, const EaSeries *s, size_t i)
{
    if (is_grid_kind(s)) return coord(s, i, value_dim(c, s));
    if (has_chan(c->cd)) return coord(s, i, c->cd);
    return NAN;
}

static void cb_setup(const Ctx *c, CBar *cb)
{
    Range r;
    size_t k, i;
    int need = has_chan(c->cd);
    int label_dim = c->cd;
    char tmp[64];

    memset(cb, 0, sizeof *cb);
    r_init(&r);
    for (k = 0; k < c->plot->series_count; k++) {
        const EaSeries *s = c->plot->series[k];
        if (is_grid_kind(s) && value_dim(c, s) != EA_CHAN_NONE) {
            if (!has_chan(c->cd)) label_dim = value_dim(c, s);
            need = 1;
        }
    }
    if (!need) return;
    for (k = 0; k < c->plot->series_count; k++) {
        const EaSeries *s = c->plot->series[k];
        for (i = 0; i < s->count; i++) r_add(&r, cval(c, s, i));
    }
    if (r.n == 0) return;
    axis_build(c, has_chan(c->cd) ? c->cd : EA_CHAN_NONE, &r, 0, 0, 0.0, 6, &cb->ax);
    cb->on = 1;
    snprintf(cb->label, sizeof cb->label, "%s", dlabel(c, label_dim, tmp, sizeof tmp));
}

static double cb_t(const CBar *cb, double v)
{
    double t = afrac(&cb->ax, v);
    return SIMPLE_ISFINITE(t) ? clampd(t, 0.0, 1.0) : NAN;
}

static void chan_setup(const Ctx *c, int dim, Chan *ch)
{
    Range r;
    memset(ch, 0, sizeof *ch);
    if (!has_chan(dim)) return;
    dim_range(c, dim, &r);
    if (r.n == 0) return;
    axis_build(c, dim, &r, 0, 0, 0.0, 4, &ch->ax);
    ch->on = 1;
}

static double chan_t(const Chan *ch, const EaSeries *s, size_t i, int dim)
{
    double t;
    if (!ch->on) return NAN;
    t = afrac(&ch->ax, coord(s, i, dim));
    return SIMPLE_ISFINITE(t) ? clampd(t, 0.0, 1.0) : NAN;
}

static void vis_setup(const Ctx *c, Vis *v)
{
    cb_setup(c, &v->cb);
    chan_setup(c, c->sd, &v->sz);
    chan_setup(c, c->od, &v->op);
}

static void pcolor(const Ctx *c, const Vis *v, const EaSeries *s, size_t si, size_t i, char out[32])
{
    if (v->cb.on) {
        double t = cb_t(&v->cb, cval(c, s, i));
        if (SIMPLE_ISFINITE(t)) {
            ea_viz_rgb_hex(ea_viz_colormap_rgb(series_cmap(c, s), t), out);
            return;
        }
    }
    snprintf(out, 32, "%s", series_color(s, si));
}

static double point_radius(const Ctx *c, const Vis *v, const EaSeries *s, size_t i, double def)
{
    double r = s_mr(s, def);
    double t = chan_t(&v->sz, s, i, c->sd);
    if (SIMPLE_ISFINITE(t)) r *= 0.45 + 1.55 * t;
    return r;
}

static double point_opacity(const Ctx *c, const Vis *v, const EaSeries *s, size_t i)
{
    double o = s_op(s);
    double t = chan_t(&v->op, s, i, c->od);
    if (SIMPLE_ISFINITE(t)) o *= 0.2 + 0.8 * t;
    return o;
}

/* ========================================================================= *
 * SVG PRIMITIVES                                                            *
 * ========================================================================= */

static void wattr(const Ctx *c, const char *s)
{
    ea_viz_write_xml_escaped(c->fp, s ? s : "");
}

static void w_dash(const Ctx *c, EaVizDash d, double w)
{
    switch (d) {
    case EA_DASH_DASHED:
        fprintf(c->fp, " stroke-dasharray=\"%.1f %.1f\"", w * 3.5 + 3.0, w * 2.0 + 2.5);
        break;
    case EA_DASH_DOTTED:
        fprintf(c->fp, " stroke-dasharray=\"0.1 %.1f\"", w * 2.0 + 2.0);
        break;
    case EA_DASH_DASHDOT:
        fprintf(c->fp, " stroke-dasharray=\"%.1f %.1f 0.1 %.1f\"", w * 3.5 + 3.0, w + 2.5, w + 2.5);
        break;
    default:
        break;
    }
}

static void e_line(const Ctx *c, double x1, double y1, double x2, double y2,
                   const char *stroke, double w, double op, EaVizDash dash)
{
    fprintf(c->fp, "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"",
            F(x1), F(y1), F(x2), F(y2));
    wattr(c, stroke);
    fprintf(c->fp, "\" stroke-width=\"%.2f\" stroke-opacity=\"%.2f\" stroke-linecap=\"round\"",
            w, clampd(op, 0.0, 1.0));
    w_dash(c, dash, w);
    fputs("/>\n", c->fp);
}

static void e_rect(const Ctx *c, double x, double y, double w, double h,
                   const char *fill, double op, const char *stroke, double sw)
{
    fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"",
            F(x), F(y), F(fmax(w, 0.0)), F(fmax(h, 0.0)));
    wattr(c, fill);
    fprintf(c->fp, "\" fill-opacity=\"%.2f\"", clampd(op, 0.0, 1.0));
    if (stroke != NULL) {
        fputs(" stroke=\"", c->fp);
        wattr(c, stroke);
        fprintf(c->fp, "\" stroke-width=\"%.2f\"", sw);
    }
    fputs("/>\n", c->fp);
}

static void e_text(const Ctx *c, double x, double y, double size, const char *anchor,
                   const char *fill, int bold, double rot, const char *s)
{
    FILE *fp = c->fp;
    fprintf(fp, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"%.1f\" text-anchor=\"%s\" fill=\"%s\"%s",
            F(x), F(y), size, anchor, fill, bold ? " font-weight=\"600\"" : "");
    if (rot != 0.0) fprintf(fp, " transform=\"rotate(%.1f %.2f %.2f)\"", rot, F(x), F(y));
    fputc('>', fp);
    ea_viz_write_xml_escaped(fp, s ? s : "");
    fputs("</text>\n", fp);
}

static void mk_tail(const Ctx *c, const char *fill, double op, double r)
{
    fputs(" fill=\"", c->fp);
    wattr(c, fill);
    fprintf(c->fp, "\" fill-opacity=\"%.2f\"", clampd(op, 0.0, 1.0));
    if (r >= 2.2)
        fprintf(c->fp, " stroke=\"%s\" stroke-opacity=\"0.55\" stroke-width=\"0.6\"", c->th->panel);
    fputs("/>\n", c->fp);
}

static void e_marker(const Ctx *c, EaVizMarker m, double x, double y, double r,
                     const char *fill, double op)
{
    FILE *fp = c->fp;
    x = F(x); y = F(y);
    if (r < 0.5) r = 0.5;
    switch (m) {
    case EA_MARKER_SQUARE:
        fprintf(fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\"",
                x - r, y - r, 2.0 * r, 2.0 * r);
        break;
    case EA_MARKER_TRIANGLE:
        fprintf(fp, "<polygon points=\"%.2f,%.2f %.2f,%.2f %.2f,%.2f\"",
                x, y - r * 1.15, x + r * 1.05, y + r * 0.85, x - r * 1.05, y + r * 0.85);
        break;
    case EA_MARKER_DIAMOND:
        fprintf(fp, "<polygon points=\"%.2f,%.2f %.2f,%.2f %.2f,%.2f %.2f,%.2f\"",
                x, y - r * 1.25, x + r * 1.25, y, x, y + r * 1.25, x - r * 1.25, y);
        break;
    case EA_MARKER_CROSS:
        fprintf(fp, "<path d=\"M%.2f %.2fL%.2f %.2fM%.2f %.2fL%.2f %.2f\" fill=\"none\" stroke=\"",
                x - r, y - r, x + r, y + r, x - r, y + r, x + r, y - r);
        wattr(c, fill);
        fprintf(fp, "\" stroke-width=\"%.2f\" stroke-opacity=\"%.2f\" stroke-linecap=\"round\"/>\n",
                fmax(1.2, r * 0.4), clampd(op, 0.0, 1.0));
        return;
    case EA_MARKER_CIRCLE:
    case EA_MARKER_NONE:
    default:
        fprintf(fp, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\"", x, y, r);
        break;
    }
    mk_tail(c, fill, op, r);
}

static EaVizMarker eff_marker(const EaSeries *s)
{
    return s->marker == EA_MARKER_NONE ? EA_MARKER_CIRCLE : s->marker;
}

/* ========================================================================= *
 * FRAME, LEGEND, COLORBAR                                                   *
 * ========================================================================= */

static int has_text(const char *s)
{
    return s != NULL && s[0] != '\0';
}

static double top_margin(const Ctx *c)
{
    double t = 20.0;
    if (has_text(c->plot->title)) t += 30.0;
    if (has_text(c->plot->subtitle)) t += 20.0;
    return t + 14.0;
}

static void begin_svg(const Ctx *c)
{
    FILE *fp = c->fp;
    double ty = 34.0;
    fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", fp);
    fprintf(fp, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.0f\" height=\"%.0f\" "
                "viewBox=\"0 0 %.0f %.0f\" font-family=\"%s\">\n",
            c->W, c->H, c->W, c->H, SVG_FONT);
    fputs("<title>", fp);
    ea_viz_write_xml_escaped(fp, has_text(c->plot->title) ? c->plot->title : "EALib plot");
    fputs("</title>\n", fp);
    fprintf(fp, "<rect x=\"0\" y=\"0\" width=\"%.0f\" height=\"%.0f\" fill=\"%s\"/>\n",
            c->W, c->H, c->th->bg);
    if (has_text(c->plot->title)) {
        e_text(c, 24.0, ty, 19.0, "start", c->th->text, 1, 0.0, c->plot->title);
        ty += 20.0;
    }
    if (has_text(c->plot->subtitle))
        e_text(c, 24.0, ty, 12.5, "start", c->th->text2, 0, 0.0, c->plot->subtitle);
}

static void end_svg(const Ctx *c)
{
    fputs("</svg>\n", c->fp);
}

static int legend_on(const Ctx *c)
{
    return c->plot->show_legend && c->plot->series_count > 0;
}

#define LEGEND_MAX_ROWS 24
#define LEGEND_MAX_CHARS 26

static double legend_width(const Ctx *c)
{
    size_t k, n = c->plot->series_count;
    size_t maxc = 6;
    char tmp[32], lab[128];
    if (n > LEGEND_MAX_ROWS) n = LEGEND_MAX_ROWS;
    for (k = 0; k < n; k++) {
        size_t len;
        trunc_label(series_label(c->plot->series[k], k, tmp, sizeof tmp), LEGEND_MAX_CHARS, lab, sizeof lab);
        len = 0;
        for (const char *p = lab; *p; p++) if (((unsigned char)*p & 0xC0u) != 0x80u) len++;
        if (len > maxc) maxc = len;
    }
    return 44.0 + 6.4 * (double)maxc;
}

static void legend_swatch(const Ctx *c, const EaSeries *s, size_t si, double x, double y)
{
    const char *col = series_color(s, si);
    double lw = s_lw(s), op = s_op(s);
    EaVizMarker m = eff_marker(s);
    double mr = fmin(s_mr(s, 3.5), 5.0);
    int k;
    switch (s->kind) {
    case EA_SERIES_LINE:
    case EA_SERIES_STEP:
        e_line(c, x, y, x + 24.0, y, col, lw, op, s->dash);
        if (s->marker != EA_MARKER_NONE) e_marker(c, s->marker, x + 12.0, y, mr, col, op);
        break;
    case EA_SERIES_LINE_MARKERS:
        e_line(c, x, y, x + 24.0, y, col, lw, op, s->dash);
        e_marker(c, m, x + 12.0, y, mr, col, op);
        break;
    case EA_SERIES_SCATTER:
        e_marker(c, m, x + 12.0, y, mr, col, op);
        break;
    case EA_SERIES_STEM:
        e_line(c, x + 12.0, y + 6.0, x + 12.0, y - 2.0, col, lw, op, EA_DASH_SOLID);
        e_marker(c, m, x + 12.0, y - 3.0, mr, col, op);
        break;
    case EA_SERIES_HEATMAP:
    case EA_SERIES_SURFACE:
        for (k = 0; k < 6; k++) {
            char hx[8];
            ea_viz_rgb_hex(ea_viz_colormap_rgb(series_cmap(c, s), (double)k / 5.0), hx);
            e_rect(c, x + 4.0 * (double)k, y - 6.0, 4.2, 12.0, hx, op, NULL, 0.0);
        }
        break;
    case EA_SERIES_BAR:
    case EA_SERIES_HISTOGRAM:
    default:
        e_rect(c, x + 2.0, y - 6.0, 20.0, 12.0, col, op, NULL, 0.0);
        break;
    }
}

/* Draws the series legend; returns its height. */
static double draw_legend(const Ctx *c, double x, double y)
{
    size_t k, n = c->plot->series_count, shown = n;
    double w = legend_width(c), h;
    char tmp[32], lab[128];
    if (shown > LEGEND_MAX_ROWS) shown = LEGEND_MAX_ROWS;
    h = 12.0 + 21.0 * (double)shown + (n > shown ? 18.0 : 0.0);
    fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" rx=\"6\" "
                   "fill=\"%s\" stroke=\"%s\" stroke-width=\"1\"/>\n",
            F(x), F(y), F(w), F(h), c->th->panel, c->th->border);
    for (k = 0; k < shown; k++) {
        double cy = y + 16.0 + 21.0 * (double)k;
        legend_swatch(c, c->plot->series[k], k, x + 8.0, cy);
        trunc_label(series_label(c->plot->series[k], k, tmp, sizeof tmp), LEGEND_MAX_CHARS, lab, sizeof lab);
        e_text(c, x + 38.0, cy + 4.0, 11.5, "start", c->th->text, 0, 0.0, lab);
    }
    if (n > shown) {
        snprintf(tmp, sizeof tmp, "+ %zu more", n - shown);
        e_text(c, x + 8.0, y + 16.0 + 21.0 * (double)shown + 2.0, 10.5, "start", c->th->text2, 0, 0.0, tmp);
    }
    return h;
}

static void draw_colorbar(Ctx *c, double x, double y, double avail, const CBar *cb)
{
    FILE *fp = c->fp;
    double bh = clampd(avail - 34.0, 70.0, 230.0);
    double by = y + 22.0;
    int gid = c->grad_id++, k, i;
    char lab[128], tb[48];
    trunc_label(cb->label, 14, lab, sizeof lab);
    e_text(c, x, y + 10.0, 11.5, "start", c->th->text2, 1, 0.0, lab);
    fprintf(fp, "<defs><linearGradient id=\"cbg%d\" x1=\"0\" y1=\"1\" x2=\"0\" y2=\"0\">", gid);
    for (k = 0; k <= 24; k++) {
        char hx[8];
        ea_viz_rgb_hex(ea_viz_colormap_rgb(c->plot->cmap, (double)k / 24.0), hx);
        fprintf(fp, "<stop offset=\"%.4f\" stop-color=\"%s\"/>", (double)k / 24.0, hx);
    }
    fputs("</linearGradient></defs>\n", fp);
    fprintf(fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"14\" height=\"%.2f\" fill=\"url(#cbg%d)\" "
                "stroke=\"%s\" stroke-width=\"1\"/>\n", F(x), F(by), F(bh), gid, c->th->border);
    for (i = 0; i < cb->ax.nt; i++) {
        double f = afrac(&cb->ax, cb->ax.log ? pow(10.0, cb->ax.ticks[i]) : cb->ax.ticks[i]);
        double ty;
        if (!SIMPLE_ISFINITE(f) || f < -1e-9 || f > 1.0 + 1e-9) continue;
        ty = by + (1.0 - f) * bh;
        e_line(c, x + 14.0, ty, x + 19.0, ty, c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
        tick_text(&cb->ax, cb->ax.ticks[i], tb, sizeof tb);
        e_text(c, x + 23.0, ty + 3.8, 10.5, "start", c->th->text2, 0, 0.0, tb);
    }
}

static void draw_right_panel(Ctx *c, const Layout *L, const Vis *v)
{
    double y = L->plot.y;
    if (legend_on(c)) y += draw_legend(c, L->rx, y) + 24.0;
    if (v->cb.on) draw_colorbar(c, L->rx, y, L->plot.y + L->plot.h - y, &v->cb);
}

static void make_layout(const Ctx *c, int cb_on, double left, double bottom, Layout *L)
{
    double rw = 0.0, reserve;
    if (legend_on(c)) rw = legend_width(c);
    if (cb_on && rw < 92.0) rw = 92.0;
    reserve = rw > 0.0 ? rw + 26.0 : 0.0;
    L->plot.x = left;
    L->plot.y = top_margin(c);
    L->plot.w = fmax(c->W - left - 24.0 - reserve, 60.0);
    L->plot.h = fmax(c->H - L->plot.y - bottom, 60.0);
    L->rx = L->plot.x + L->plot.w + 26.0;
}

/* Standard axes (box, ticks, tick labels and titles) for a Cartesian plot. */
static void draw_axes_xy(const Ctx *c, const Box *b, const Axis *xa, const Axis *ya,
                         const char *xlabel, const char *ylabel, int draw_yticks)
{
    char tb[48];
    int i;
    fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"none\" "
                   "stroke=\"%s\" stroke-width=\"1\"/>\n",
            F(b->x), F(b->y), F(b->w), F(b->h), c->th->axis);
    for (i = 0; i < xa->nt; i++) {
        double f = (xa->ticks[i] - xa->lo) / (xa->hi - xa->lo);
        double x;
        if (f < -1e-9 || f > 1.0 + 1e-9) continue;
        x = b->x + f * b->w;
        e_line(c, x, b->y + b->h, x, b->y + b->h + 5.0, c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
        tick_text(xa, xa->ticks[i], tb, sizeof tb);
        e_text(c, x, b->y + b->h + 19.0, 11.0, "middle", c->th->text2, 0, 0.0, tb);
    }
    if (draw_yticks) {
        for (i = 0; i < ya->nt; i++) {
            double f = (ya->ticks[i] - ya->lo) / (ya->hi - ya->lo);
            double y;
            if (f < -1e-9 || f > 1.0 + 1e-9) continue;
            y = b->y + (1.0 - f) * b->h;
            e_line(c, b->x - 5.0, y, b->x, y, c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
            tick_text(ya, ya->ticks[i], tb, sizeof tb);
            e_text(c, b->x - 9.0, y + 3.8, 11.0, "end", c->th->text2, 0, 0.0, tb);
        }
    }
    if (has_text(xlabel))
        e_text(c, b->x + b->w * 0.5, b->y + b->h + 42.0, 12.5, "middle", c->th->text, 1, 0.0, xlabel);
    if (has_text(ylabel))
        e_text(c, 18.0, b->y + b->h * 0.5, 12.5, "middle", c->th->text, 1, -90.0, ylabel);
}

static void draw_grid_xy(const Ctx *c, const Box *b, const Axis *xa, const Axis *ya, int draw_y)
{
    int i;
    for (i = 0; i < xa->nt; i++) {
        double f = (xa->ticks[i] - xa->lo) / (xa->hi - xa->lo);
        double x;
        if (f < 0.0 || f > 1.0) continue;
        x = b->x + f * b->w;
        e_line(c, x, b->y, x, b->y + b->h, c->th->grid, 1.0, 1.0, EA_DASH_SOLID);
    }
    if (!draw_y) return;
    for (i = 0; i < ya->nt; i++) {
        double f = (ya->ticks[i] - ya->lo) / (ya->hi - ya->lo);
        double y;
        if (f < 0.0 || f > 1.0) continue;
        y = b->y + (1.0 - f) * b->h;
        e_line(c, b->x, y, b->x + b->w, y, c->th->grid, 1.0, 1.0, EA_DASH_SOLID);
    }
}

static size_t max_tick_chars(const Axis *a)
{
    size_t mx = 1;
    char tb[48];
    int i;
    for (i = 0; i < a->nt; i++) {
        tick_text(a, a->ticks[i], tb, sizeof tb);
        if (strlen(tb) > mx) mx = strlen(tb);
    }
    return mx;
}

/* ========================================================================= *
 * 1D / 2D CARTESIAN RENDERER                                                *
 * ========================================================================= */

typedef struct {
    double *cx;     /* bin centers */
    double *cnt;    /* bin heights */
    size_t n;
    double bw;      /* bin width */
} Hist;

static void hist_free(Hist *h)
{
    free(h->cx);
    h->cx = NULL; h->cnt = NULL; h->n = 0;
}

static double min_step(const EaSeries *s, int dim)
{
    size_t i;
    double prev = NAN, best = 0.0;
    if (dim == EA_CHAN_INDEX) return 1.0;
    for (i = 0; i < s->count; i++) {
        double v = coord(s, i, dim);
        if (!SIMPLE_ISFINITE(v)) continue;
        if (SIMPLE_ISFINITE(prev)) {
            double d = fabs(v - prev);
            if (d > 0.0 && (best <= 0.0 || d < best)) best = d;
        }
        prev = v;
    }
    return best > 0.0 ? best : 1.0;
}

/* Returns 0 on success, 1 on allocation failure. */
static int hist_get(const EaSeries *s, Hist *h)
{
    size_t i, n = 0;
    memset(h, 0, sizeof *h);
    h->bw = 1.0;
    if (s->count == 0 || s->data == NULL) return 0;
    if (s->dims >= 2) {
        double prev = NAN, best = 0.0;
        h->cx = (double *)malloc(2 * s->count * sizeof(double));
        if (h->cx == NULL) return 1;
        h->cnt = h->cx + s->count;
        for (i = 0; i < s->count; i++) {
            double x = s->data[i * s->dims], y = s->data[i * s->dims + 1];
            if (!SIMPLE_ISFINITE(x) || !SIMPLE_ISFINITE(y)) continue;
            if (SIMPLE_ISFINITE(prev)) {
                double d = fabs(x - prev);
                if (d > 0.0 && (best <= 0.0 || d < best)) best = d;
            }
            prev = x;
            h->cx[n] = x; h->cnt[n] = y; n++;
        }
        h->n = n;
        h->bw = (SIMPLE_ISFINITE(s->hist_bin_width) && s->hist_bin_width > 0.0) ? s->hist_bin_width
              : (best > 0.0 ? best : 1.0);
    } else {
        Range r;
        size_t nb, k;
        double bw;
        r_init(&r);
        for (i = 0; i < s->count; i++) r_add(&r, s->data[i * s->dims]);
        if (r.n == 0) return 0;
        bw = (SIMPLE_ISFINITE(s->hist_bin_width) && s->hist_bin_width > 0.0) ? s->hist_bin_width
           : (r.hi > r.lo ? (r.hi - r.lo) / 10.0 : 1.0);
        nb = (r.hi > r.lo) ? (size_t)floor((r.hi - r.lo) / bw) + 1 : 1;
        if (nb > 512) { nb = 512; bw = (r.hi - r.lo) / 512.0; }
        h->cx = (double *)calloc(2 * nb, sizeof(double));
        if (h->cx == NULL) return 1;
        h->cnt = h->cx + nb;
        for (k = 0; k < nb; k++) h->cx[k] = r.lo + ((double)k + 0.5) * bw;
        for (i = 0; i < s->count; i++) {
            double v = s->data[i * s->dims];
            size_t idx;
            if (!SIMPLE_ISFINITE(v)) continue;
            idx = (size_t)floor((v - r.lo) / bw);
            if (idx >= nb) idx = nb - 1;
            h->cnt[idx] += 1.0;
        }
        h->n = nb;
        h->bw = bw;
    }
    return 0;
}

/* Cell edges (n + 1 values) of a structured grid along u (columns) or v (rows). */
static double *grid_edges(const EaSeries *s, int dim, int along_u)
{
    size_t n = along_u ? s->grid_u : s->grid_v, k;
    double *e;
    double *pos;
    if (n == 0) return NULL;
    e = (double *)malloc((2 * n + 1) * sizeof(double));
    if (e == NULL) return NULL;
    pos = e + n + 1;
    for (k = 0; k < n; k++) pos[k] = coord(s, along_u ? k : k * s->grid_u, dim);
    if (n == 1) {
        e[0] = pos[0] - 0.5;
        e[1] = pos[0] + 0.5;
    } else {
        e[0] = pos[0] - (pos[1] - pos[0]) * 0.5;
        for (k = 1; k < n; k++) e[k] = 0.5 * (pos[k - 1] + pos[k]);
        e[n] = pos[n - 1] + (pos[n - 1] - pos[n - 2]) * 0.5;
    }
    return e;
}

static void draw_heatmap(Ctx *c, const Box *b, const Axis *xa, const Axis *ya, const Vis *v,
                         const EaSeries *s, int xd, int yd)
{
    size_t iu, iv, nu = s->grid_u, nv = s->grid_v;
    int vd = value_dim(c, s);
    double *ex = grid_edges(s, xd, 1), *ey = grid_edges(s, yd, 0);
    double op = s_op(s);
    if (ex == NULL || ey == NULL) {
        c->err = EA_VIZ_ERR_ALLOC;
        free(ex); free(ey);
        return;
    }
    for (iv = 0; iv < nv; iv++) {
        double y0 = mapy(b, ya, ey[iv]), y1 = mapy(b, ya, ey[iv + 1]);
        if (!SIMPLE_ISFINITE(y0) || !SIMPLE_ISFINITE(y1)) continue;
        for (iu = 0; iu < nu; iu++) {
            double x0 = mapx(b, xa, ex[iu]), x1 = mapx(b, xa, ex[iu + 1]);
            double t = v->cb.on ? cb_t(&v->cb, coord(s, iv * nu + iu, vd)) : NAN;
            char hx[8];
            double rx0, ry0;
            if (!SIMPLE_ISFINITE(t) || !SIMPLE_ISFINITE(x0) || !SIMPLE_ISFINITE(x1)) continue;
            ea_viz_rgb_hex(ea_viz_colormap_rgb(series_cmap(c, s), t), hx);
            rx0 = fmin(x0, x1) - 0.25;
            ry0 = fmin(y0, y1) - 0.25;
            fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"%s\"",
                    F(rx0), F(ry0), F(fabs(x1 - x0) + 0.5), F(fabs(y1 - y0) + 0.5), hx);
            if (op < 0.999) fprintf(c->fp, " fill-opacity=\"%.2f\"", op);
            fputs("/>\n", c->fp);
        }
    }
    free(ex);
    free(ey);
}

static void write_run_pts(FILE *fp, const double *P, size_t a, size_t e, int step)
{
    size_t i;
    for (i = a; i < e; i++) {
        if (step && i > a) fprintf(fp, "%.2f,%.2f ", F(P[2 * i]), F(P[2 * (i - 1) + 1]));
        fprintf(fp, "%.2f,%.2f ", F(P[2 * i]), F(P[2 * i + 1]));
    }
}

static void draw_hist_series(Ctx *c, const Box *b, const Axis *xa, const Axis *ya,
                             const EaSeries *s, size_t si, size_t hist_n, double yb)
{
    Hist h;
    size_t k;
    double op = s_op(s) * (hist_n > 1 ? 0.62 : 0.88);
    if (hist_get(s, &h)) { c->err = EA_VIZ_ERR_ALLOC; return; }
    for (k = 0; k < h.n; k++) {
        double x0 = mapx(b, xa, h.cx[k] - 0.5 * h.bw), x1 = mapx(b, xa, h.cx[k] + 0.5 * h.bw);
        double y = mapy(b, ya, h.cnt[k]);
        if (!SIMPLE_ISFINITE(x0) || !SIMPLE_ISFINITE(x1) || !SIMPLE_ISFINITE(y)) continue;
        e_rect(c, fmin(x0, x1), fmin(y, yb), fmax(fabs(x1 - x0), 0.6), fabs(yb - y),
               series_color(s, si), op, c->th->panel, 0.8);
    }
    hist_free(&h);
}

static double jitter_of(size_t i)
{
    uint32_t h = (uint32_t)i * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (double)(h & 1023u) / 1023.0 - 0.5;
}

static void draw_xy_series(Ctx *c, const Box *b, const Axis *xa, const Axis *ya, const Vis *v,
                           size_t si, int xd, int yd, int strip, size_t nser,
                           size_t bar_slot, size_t bar_n, size_t hist_n)
{
    const EaSeries *s = c->plot->series[si];
    EaVizSeriesKind k = s->kind;
    double lw = s_lw(s), sop = s_op(s);
    const char *scol = series_color(s, si);
    size_t n = s->count, i;
    double *P;
    double yb;
    char col[32];
    int use_chan_color = v->cb.on && has_chan(c->cd);

    if (n == 0 || s->data == NULL) return;
    yb = mapy(b, ya, 0.0);
    if (!SIMPLE_ISFINITE(yb) || yb < b->y || yb > b->y + b->h) yb = b->y + b->h;

    if (k == EA_SERIES_HISTOGRAM) {
        if (!strip) draw_hist_series(c, b, xa, ya, s, si, hist_n, yb);
        return;
    }
    if (grid_valid(s) && !strip) {
        draw_heatmap(c, b, xa, ya, v, s, xd, yd);
        return;
    }

    P = (double *)malloc(2 * n * sizeof(double));
    if (P == NULL) { c->err = EA_VIZ_ERR_ALLOC; return; }
    for (i = 0; i < n; i++) {
        double x = mapx(b, xa, coord(s, i, xd));
        double y = strip ? b->y + ((double)si + 0.5) * (b->h / (double)nser)
                         : mapy(b, ya, coord(s, i, yd));
        if (!SIMPLE_ISFINITE(x) || !SIMPLE_ISFINITE(y)) { x = NAN; y = NAN; }
        P[2 * i] = x; P[2 * i + 1] = y;
    }

    if (strip) {
        double lh = b->h / (double)nser, cy = b->y + ((double)si + 0.5) * lh;
        int rug = !(k == EA_SERIES_SCATTER || k == EA_SERIES_LINE_MARKERS || grid_valid(s));
        for (i = 0; i < n; i++) {
            double x = P[2 * i];
            if (!SIMPLE_ISFINITE(x)) continue;
            pcolor(c, v, s, si, i, col);
            if (rug) {
                e_line(c, x, cy - lh * 0.32, x, cy + lh * 0.32, col, fmax(1.0, lw * 0.6),
                       point_opacity(c, v, s, i) * 0.8, EA_DASH_SOLID);
            } else {
                e_marker(c, eff_marker(s), x, cy + jitter_of(i) * lh * 0.62,
                         point_radius(c, v, s, i, 3.2), col, point_opacity(c, v, s, i) * 0.85);
            }
        }
        free(P);
        return;
    }

    if (k == EA_SERIES_LINE || k == EA_SERIES_STEP || k == EA_SERIES_LINE_MARKERS) {
        int step = (k == EA_SERIES_STEP);
        i = 0;
        while (i < n) {
            size_t a, e;
            while (i < n && !SIMPLE_ISFINITE(P[2 * i])) i++;
            a = i;
            while (i < n && SIMPLE_ISFINITE(P[2 * i])) i++;
            e = i;
            if (e <= a) continue;
            if (s->fill_area) {
                fputs("<polygon points=\"", c->fp);
                write_run_pts(c->fp, P, a, e, step);
                fprintf(c->fp, "%.2f,%.2f %.2f,%.2f\" fill=\"", F(P[2 * (e - 1)]), F(yb), F(P[2 * a]), F(yb));
                wattr(c, scol);
                fprintf(c->fp, "\" fill-opacity=\"%.2f\" stroke=\"none\"/>\n", sop * 0.2);
            }
            if (e - a < 2) continue;
            if (use_chan_color && !step) {
                size_t j;
                for (j = a; j + 1 < e; j++) {
                    double t0 = cb_t(&v->cb, cval(c, s, j)), t1 = cb_t(&v->cb, cval(c, s, j + 1));
                    double t = SIMPLE_ISFINITE(t0) ? (SIMPLE_ISFINITE(t1) ? 0.5 * (t0 + t1) : t0) : t1;
                    if (SIMPLE_ISFINITE(t)) ea_viz_rgb_hex(ea_viz_colormap_rgb(series_cmap(c, s), t), col);
                    else snprintf(col, sizeof col, "%s", scol);
                    e_line(c, P[2 * j], P[2 * j + 1], P[2 * j + 2], P[2 * j + 3], col, lw, sop, s->dash);
                }
            } else {
                fputs("<polyline fill=\"none\" stroke=\"", c->fp);
                wattr(c, scol);
                fprintf(c->fp, "\" stroke-width=\"%.2f\" stroke-opacity=\"%.2f\" "
                               "stroke-linejoin=\"round\" stroke-linecap=\"round\"", lw, sop);
                w_dash(c, s->dash, lw);
                fputs(" points=\"", c->fp);
                write_run_pts(c->fp, P, a, e, step);
                fputs("\"/>\n", c->fp);
            }
        }
    } else if (k == EA_SERIES_BAR) {
        double each = 0.8 * min_step(s, xd) / (double)(bar_n > 0 ? bar_n : 1);
        double off = ((double)bar_slot - 0.5 * (double)(bar_n > 0 ? bar_n - 1 : 0)) * each;
        for (i = 0; i < n; i++) {
            double xv = coord(s, i, xd), yv = coord(s, i, yd), x0, x1, y;
            if (!SIMPLE_ISFINITE(xv) || !SIMPLE_ISFINITE(yv)) continue;
            x0 = mapx(b, xa, xv + off - 0.5 * each);
            x1 = mapx(b, xa, xv + off + 0.5 * each);
            y = P[2 * i + 1];
            if (!SIMPLE_ISFINITE(x0) || !SIMPLE_ISFINITE(x1) || !SIMPLE_ISFINITE(y)) continue;
            pcolor(c, v, s, si, i, col);
            e_rect(c, fmin(x0, x1), fmin(y, yb), fmax(fabs(x1 - x0), 0.8), fabs(yb - y),
                   col, point_opacity(c, v, s, i), NULL, 0.0);
        }
    } else if (k == EA_SERIES_STEM) {
        for (i = 0; i < n; i++) {
            if (!SIMPLE_ISFINITE(P[2 * i])) continue;
            pcolor(c, v, s, si, i, col);
            e_line(c, P[2 * i], yb, P[2 * i], P[2 * i + 1], col, lw, point_opacity(c, v, s, i), s->dash);
        }
    }

    /* Markers */
    if (k == EA_SERIES_SCATTER || k == EA_SERIES_LINE_MARKERS || k == EA_SERIES_STEM ||
        k == EA_SERIES_HEATMAP || k == EA_SERIES_SURFACE ||
        ((k == EA_SERIES_LINE || k == EA_SERIES_STEP || k == EA_SERIES_BAR) && s->marker != EA_MARKER_NONE)) {
        for (i = 0; i < n; i++) {
            double x = P[2 * i], y = P[2 * i + 1], r;
            if (!SIMPLE_ISFINITE(x)) continue;
            r = point_radius(c, v, s, i, 3.5);
            if (x < b->x - r || x > b->x + b->w + r || y < b->y - r || y > b->y + b->h + r) continue;
            pcolor(c, v, s, si, i, col);
            e_marker(c, eff_marker(s), x, y, r, col, point_opacity(c, v, s, i));
        }
    }
    free(P);
}

static int render_xy(Ctx *c)
{
    const EaPlot *p = c->plot;
    int xd = c->xd, yd = c->yd, strip = 0, any_base = 0;
    Range rx, ry;
    Axis xa, ya;
    Vis vis;
    Layout L;
    Box b;
    size_t k, i, nser = p->series_count, bar_n = 0, hist_n = 0, bar_slot = 0;
    size_t ymax;
    char lx[96], ly[96], tmp[64];
    int cid;

    if (!has_chan(xd)) xd = EA_CHAN_INDEX;
    if (!has_chan(yd)) {
        if (xd == EA_CHAN_INDEX) yd = 0; else strip = 1;
    }

    r_init(&rx); r_init(&ry);
    for (k = 0; k < nser; k++) {
        const EaSeries *s = p->series[k];
        if (s->count == 0) continue;
        if (s->kind == EA_SERIES_HISTOGRAM) {
            Hist h;
            hist_n++;
            if (strip) continue;
            if (hist_get(s, &h)) { c->err = EA_VIZ_ERR_ALLOC; continue; }
            for (i = 0; i < h.n; i++) {
                r_add(&rx, h.cx[i] - 0.5 * h.bw);
                r_add(&rx, h.cx[i] + 0.5 * h.bw);
                r_add(&ry, h.cnt[i]);
            }
            hist_free(&h);
            any_base = 1;
            continue;
        }
        if (grid_valid(s) && !strip) {
            double *ex = grid_edges(s, xd, 1), *ey = grid_edges(s, yd, 0);
            if (ex != NULL && ey != NULL) {
                r_add(&rx, ex[0]); r_add(&rx, ex[s->grid_u]);
                r_add(&ry, ey[0]); r_add(&ry, ey[s->grid_v]);
            }
            free(ex); free(ey);
            continue;
        }
        for (i = 0; i < s->count; i++) {
            r_add(&rx, coord(s, i, xd));
            if (!strip) r_add(&ry, coord(s, i, yd));
        }
        if (s->kind == EA_SERIES_BAR) {
            double hs = 0.4 * min_step(s, xd);
            bar_n++;
            any_base = 1;
            if (rx.n > 0) { r_add(&rx, rx.lo - hs); r_add(&rx, rx.hi + hs); }
        }
        if (s->kind == EA_SERIES_STEM || s->fill_area) any_base = 1;
    }

    axis_build(c, xd, &rx, 1, 0, 0.03, (int)clampd(c->W * 0.55 / 70.0, 3.0, 12.0), &xa);
    if (strip) {
        memset(&ya, 0, sizeof ya);
        ya.lo = 0.0; ya.hi = (double)nser;
    } else {
        axis_build(c, yd, &ry, 1, any_base, 0.03, (int)clampd(c->H * 0.6 / 46.0, 3.0, 10.0), &ya);
    }
    vis_setup(c, &vis);

    ymax = strip ? 4 : max_tick_chars(&ya);
    make_layout(c, vis.cb.on, strip ? 104.0 : fmax(62.0, 40.0 + 6.8 * (double)ymax), 64.0, &L);
    b = L.plot;

    begin_svg(c);
    fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"%s\"/>\n",
            F(b.x), F(b.y), F(b.w), F(b.h), c->th->panel);
    if (p->show_grid) {
        if (strip) {
            for (k = 1; k < nser; k++) {
                double y = b.y + b.h * (double)k / (double)nser;
                e_line(c, b.x, y, b.x + b.w, y, c->th->grid, 1.0, 1.0, EA_DASH_SOLID);
            }
        }
        draw_grid_xy(c, &b, &xa, &ya, !strip);
    }

    cid = c->clip_id++;
    fprintf(c->fp, "<defs><clipPath id=\"clip%d\"><rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" "
                   "height=\"%.2f\"/></clipPath></defs>\n<g clip-path=\"url(#clip%d)\">\n",
            cid, F(b.x), F(b.y), F(b.w), F(b.h), cid);
    for (k = 0; k < nser; k++) {
        size_t slot = 0;
        if (p->series[k]->kind == EA_SERIES_BAR) slot = bar_slot++;
        draw_xy_series(c, &b, &xa, &ya, &vis, k, xd, yd, strip, nser, slot, bar_n, hist_n);
    }
    fputs("</g>\n", c->fp);

    snprintf(lx, sizeof lx, "%s", dlabel(c, xd, tmp, sizeof tmp));
    if (strip) {
        ly[0] = '\0';
        for (k = 0; k < nser; k++) {
            char sl[32], lab[128];
            trunc_label(series_label(p->series[k], k, sl, sizeof sl), 14, lab, sizeof lab);
            e_text(c, b.x - 6.0, b.y + ((double)k + 0.5) * (b.h / (double)nser) + 4.0, 10.5,
                   "end", c->th->text2, 0, 0.0, lab);
        }
    } else {
        snprintf(ly, sizeof ly, "%s", dlabel(c, yd, tmp, sizeof tmp));
    }
    draw_axes_xy(c, &b, &xa, &ya, lx, ly, !strip);
    draw_right_panel(c, &L, &vis);
    end_svg(c);
    return c->err;
}

/* ========================================================================= *
 * 3D RENDERER (perspective / orthographic, painter's algorithm)             *
 * ========================================================================= */

typedef struct {
    double ca, sa, ce, se, d;
    int persp;
    double cx, cy, scale;
} Cam;

typedef struct {
    double sx, sy, zc;      /* screen position and view depth */
    double cr, cu, cw;      /* camera-space coordinates (right, up, toward viewer) */
    double wx, wy, wz;      /* normalized world coordinates */
    int ok;
} Pt3;

enum { PR_POLY = 0, PR_LINE, PR_MARK };

typedef struct {
    double depth;
    double x[4], y[4];
    double a;               /* marker radius */
    double sw;              /* stroke width */
    double op;              /* fill / stroke opacity */
    double sop;             /* polygon stroke opacity */
    int type, n, marker, dash;
    char fill[32];
    char stroke[32];
    size_t seq;
} Prim;

typedef struct {
    Prim *v;
    size_t n, cap;
    int err;
} PrimList;

static Prim *pl_push(PrimList *l)
{
    if (l->n == l->cap) {
        size_t nc = l->cap ? l->cap * 2 : 1024;
        Prim *nv = (Prim *)realloc(l->v, nc * sizeof(Prim));
        if (nv == NULL) { l->err = EA_VIZ_ERR_ALLOC; return NULL; }
        l->v = nv; l->cap = nc;
    }
    memset(&l->v[l->n], 0, sizeof(Prim));
    l->v[l->n].seq = l->n;
    return &l->v[l->n++];
}

static int prim_cmp(const void *pa, const void *pb)
{
    const Prim *a = (const Prim *)pa, *b = (const Prim *)pb;
    if (a->depth > b->depth) return -1;
    if (a->depth < b->depth) return 1;
    if (a->seq < b->seq) return -1;
    if (a->seq > b->seq) return 1;
    return 0;
}

static void cam_cs(const Cam *m, double x, double y, double z, double *r, double *u, double *w)
{
    *r = -m->sa * x + m->ca * y;
    *u = -m->se * m->ca * x - m->se * m->sa * y + m->ce * z;
    *w = m->ce * m->ca * x + m->ce * m->sa * y + m->se * z;
}

static void cam_proj(const Cam *m, double x, double y, double z, double *sx, double *sy, double *zc)
{
    double r, u, w, k = 1.0;
    cam_cs(m, x, y, z, &r, &u, &w);
    *zc = m->d - w;
    if (m->persp && *zc > 1e-6) k = m->d / *zc;
    *sx = m->cx + m->scale * r * k;
    *sy = m->cy - m->scale * u * k;
}

static double nrm3(const Axis *a, double v)
{
    double f = afrac(a, v);
    if (!SIMPLE_ISFINITE(f) || f < -0.0005 || f > 1.0005) return NAN;
    return 2.0 * clampd(f, 0.0, 1.0) - 1.0;
}

static void shade_hex(EaRGB base, double shade, char out[32])
{
    EaRGB o;
    char hx[8];
    o.r = (uint8_t)clampd((double)base.r * shade, 0.0, 255.0);
    o.g = (uint8_t)clampd((double)base.g * shade, 0.0, 255.0);
    o.b = (uint8_t)clampd((double)base.b * shade, 0.0, 255.0);
    ea_viz_rgb_hex(o, hx);
    snprintf(out, 32, "%s", hx);
}

static void prim_line(PrimList *pl, double x1, double y1, double x2, double y2, double depth,
                      const char *col, double w, double op, EaVizDash dash)
{
    Prim *p = pl_push(pl);
    if (p == NULL) return;
    p->type = PR_LINE; p->depth = depth;
    p->x[0] = x1; p->y[0] = y1; p->x[1] = x2; p->y[1] = y2;
    p->sw = w; p->op = op; p->dash = (int)dash;
    snprintf(p->fill, sizeof p->fill, "%s", col);
}

static void collect_series_3d(Ctx *c, const Cam *m, const Axis *ax, const Vis *v, size_t si,
                              double zfloor, PrimList *pl)
{
    const EaSeries *s = c->plot->series[si];
    EaVizSeriesKind k = s->kind;
    size_t n = s->count, i;
    Pt3 *P;
    double lw = s_lw(s), sop = s_op(s);
    const char *scol = series_color(s, si);
    int chan_color = v->cb.on && has_chan(c->cd);
    char col[32];

    if (n == 0 || s->data == NULL || k == EA_SERIES_HISTOGRAM) return;
    P = (Pt3 *)malloc(n * sizeof(Pt3));
    if (P == NULL) { pl->err = EA_VIZ_ERR_ALLOC; return; }
    for (i = 0; i < n; i++) {
        Pt3 *q = &P[i];
        q->wx = nrm3(&ax[0], coord(s, i, c->xd));
        q->wy = nrm3(&ax[1], coord(s, i, c->yd));
        q->wz = nrm3(&ax[2], coord(s, i, c->zd));
        q->ok = SIMPLE_ISFINITE(q->wx) && SIMPLE_ISFINITE(q->wy) && SIMPLE_ISFINITE(q->wz);
        if (q->ok) {
            cam_proj(m, q->wx, q->wy, q->wz, &q->sx, &q->sy, &q->zc);
            cam_cs(m, q->wx, q->wy, q->wz, &q->cr, &q->cu, &q->cw);
        }
    }

    if (grid_valid(s)) {
        size_t nu = s->grid_u, nv = s->grid_v, iu, iv;
        EaRGB base = parse_color(scol);
        const double L0 = -0.35, L1 = 0.55, L2 = 0.75;
        double ln = sqrt(L0 * L0 + L1 * L1 + L2 * L2);
        for (iv = 0; iv + 1 < nv; iv++) {
            for (iu = 0; iu + 1 < nu; iu++) {
                size_t id[4];
                const Pt3 *q[4];
                Prim *p;
                double tsum = 0.0, depth = 0.0, shade = 1.0;
                int tn = 0, j, ok = 1;
                id[0] = iv * nu + iu; id[1] = id[0] + 1; id[2] = id[0] + nu + 1; id[3] = id[0] + nu;
                for (j = 0; j < 4; j++) {
                    q[j] = &P[id[j]];
                    if (!q[j]->ok) { ok = 0; break; }
                }
                if (!ok) continue;
                for (j = 0; j < 4; j++) {
                    double t = v->cb.on ? cb_t(&v->cb, cval(c, s, id[j])) : NAN;
                    if (SIMPLE_ISFINITE(t)) { tsum += t; tn++; }
                    depth += q[j]->zc * 0.25;
                }
                {
                    double d1x = q[2]->cr - q[0]->cr, d1y = q[2]->cu - q[0]->cu, d1z = q[2]->cw - q[0]->cw;
                    double d2x = q[3]->cr - q[1]->cr, d2y = q[3]->cu - q[1]->cu, d2z = q[3]->cw - q[1]->cw;
                    double nx = d1y * d2z - d1z * d2y;
                    double ny = d1z * d2x - d1x * d2z;
                    double nz = d1x * d2y - d1y * d2x;
                    double nl = sqrt(nx * nx + ny * ny + nz * nz);
                    if (nl > 1e-12) {
                        double dot;
                        if (nz < 0.0) { nx = -nx; ny = -ny; nz = -nz; }
                        dot = (nx * L0 + ny * L1 + nz * L2) / (nl * ln);
                        shade = 0.42 + 0.58 * clampd(dot, 0.0, 1.0);
                    }
                }
                p = pl_push(pl);
                if (p == NULL) { free(P); return; }
                p->type = PR_POLY; p->n = 4; p->depth = depth;
                for (j = 0; j < 4; j++) { p->x[j] = q[j]->sx; p->y[j] = q[j]->sy; }
                if (tn > 0) shade_hex(ea_viz_colormap_rgb(series_cmap(c, s), tsum / (double)tn), shade, p->fill);
                else shade_hex(base, shade, p->fill);
                p->op = sop;
                if (s->wireframe) {
                    snprintf(p->stroke, sizeof p->stroke, "%s", c->th->wire);
                    p->sw = 0.5; p->sop = 0.4;
                } else {
                    snprintf(p->stroke, sizeof p->stroke, "%s", p->fill);
                    p->sw = 0.6; p->sop = sop;
                }
            }
        }
        free(P);
        return;
    }

    if (k == EA_SERIES_LINE || k == EA_SERIES_STEP || k == EA_SERIES_LINE_MARKERS) {
        for (i = 0; i + 1 < n; i++) {
            if (!P[i].ok || !P[i + 1].ok) continue;
            if (chan_color) {
                double t0 = cb_t(&v->cb, cval(c, s, i)), t1 = cb_t(&v->cb, cval(c, s, i + 1));
                double t = SIMPLE_ISFINITE(t0) ? (SIMPLE_ISFINITE(t1) ? 0.5 * (t0 + t1) : t0) : t1;
                if (SIMPLE_ISFINITE(t)) ea_viz_rgb_hex(ea_viz_colormap_rgb(series_cmap(c, s), t), col);
                else snprintf(col, sizeof col, "%s", scol);
            } else {
                snprintf(col, sizeof col, "%s", scol);
            }
            prim_line(pl, P[i].sx, P[i].sy, P[i + 1].sx, P[i + 1].sy, 0.5 * (P[i].zc + P[i + 1].zc),
                      col, lw, sop, s->dash);
        }
    } else if (k == EA_SERIES_STEM || k == EA_SERIES_BAR) {
        for (i = 0; i < n; i++) {
            double fx, fy, fz;
            if (!P[i].ok) continue;
            cam_proj(m, P[i].wx, P[i].wy, zfloor, &fx, &fy, &fz);
            pcolor(c, v, s, si, i, col);
            prim_line(pl, fx, fy, P[i].sx, P[i].sy, 0.5 * (fz + P[i].zc), col,
                      k == EA_SERIES_BAR ? fmax(lw, 3.0) : lw, point_opacity(c, v, s, i), s->dash);
        }
    }

    if (k == EA_SERIES_SCATTER || k == EA_SERIES_LINE_MARKERS || k == EA_SERIES_STEM ||
        is_grid_kind(s) ||
        ((k == EA_SERIES_LINE || k == EA_SERIES_STEP || k == EA_SERIES_BAR) && s->marker != EA_MARKER_NONE)) {
        for (i = 0; i < n; i++) {
            Prim *p;
            double r;
            if (!P[i].ok) continue;
            r = point_radius(c, v, s, i, 3.5);
            if (m->persp && P[i].zc > 1e-6) r *= clampd(m->d / P[i].zc, 0.7, 1.5);
            p = pl_push(pl);
            if (p == NULL) break;
            p->type = PR_MARK; p->depth = P[i].zc;
            p->x[0] = P[i].sx; p->y[0] = P[i].sy; p->a = r;
            p->marker = (int)eff_marker(s);
            p->op = point_opacity(c, v, s, i);
            pcolor(c, v, s, si, i, p->fill);
        }
    }
    free(P);
}

static void emit_prims(const Ctx *c, const PrimList *pl)
{
    size_t i;
    FILE *fp = c->fp;
    for (i = 0; i < pl->n; i++) {
        const Prim *p = &pl->v[i];
        int j;
        switch (p->type) {
        case PR_POLY:
            fputs("<polygon points=\"", fp);
            for (j = 0; j < p->n; j++) fprintf(fp, "%.2f,%.2f ", F(p->x[j]), F(p->y[j]));
            fputs("\" fill=\"", fp);
            wattr(c, p->fill);
            fprintf(fp, "\" fill-opacity=\"%.2f\" stroke=\"", clampd(p->op, 0.0, 1.0));
            wattr(c, p->stroke);
            fprintf(fp, "\" stroke-opacity=\"%.2f\" stroke-width=\"%.2f\" stroke-linejoin=\"round\"/>\n",
                    clampd(p->sop, 0.0, 1.0), p->sw);
            break;
        case PR_LINE:
            e_line(c, p->x[0], p->y[0], p->x[1], p->y[1], p->fill, p->sw, p->op, (EaVizDash)p->dash);
            break;
        default:
            e_marker(c, (EaVizMarker)p->marker, p->x[0], p->y[0], p->a, p->fill, p->op);
            break;
        }
    }
}

static void world_pt(int which, double t, const double fix[3], double out[3])
{
    out[0] = fix[0]; out[1] = fix[1]; out[2] = fix[2];
    out[which] = t;
}

static void draw_axis3d(const Ctx *c, const Cam *m, const Axis *a, int which, const double fix[3],
                        double ocx, double ocy, const char *title)
{
    int i;
    double w[3], sx, sy, zc, dx, dy, len;
    char tb[48];
    for (i = 0; i < a->nt; i++) {
        double f = (a->ticks[i] - a->lo) / (a->hi - a->lo), px, py;
        const char *anchor = "middle";
        if (f < -1e-9 || f > 1.0 + 1e-9) continue;
        world_pt(which, 2.0 * f - 1.0, fix, w);
        cam_proj(m, w[0], w[1], w[2], &sx, &sy, &zc);
        dx = sx - ocx; dy = sy - ocy;
        len = sqrt(dx * dx + dy * dy);
        if (len < 1e-6) { dx = 0.0; dy = 1.0; len = 1.0; }
        dx /= len; dy /= len;
        e_line(c, sx, sy, sx + dx * 5.0, sy + dy * 5.0, c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
        px = sx + dx * 8.0; py = sy + dy * 8.0;
        if (dx > 0.45) anchor = "start";
        else if (dx < -0.45) anchor = "end";
        tick_text(a, a->ticks[i], tb, sizeof tb);
        e_text(c, px, py + 4.0 + 4.0 * dy, 10.5, anchor, c->th->text2, 0, 0.0, tb);
    }
    {
        const char *anchor = "middle";
        world_pt(which, 0.0, fix, w);
        cam_proj(m, w[0], w[1], w[2], &sx, &sy, &zc);
        dx = sx - ocx; dy = sy - ocy;
        len = sqrt(dx * dx + dy * dy);
        if (len < 1e-6) { dx = 0.0; dy = 1.0; len = 1.0; }
        dx /= len; dy /= len;
        if (dx > 0.45) anchor = "start";
        else if (dx < -0.45) anchor = "end";
        if (has_text(title))
            e_text(c, sx + dx * 46.0, sy + dy * 46.0 + 4.0, 12.5, anchor, c->th->text, 1, 0.0, title);
    }
}

static int render_3d(Ctx *c)
{
    const EaPlot *p = c->plot;
    int dims[3];
    Range rr[3];
    Axis ax[3];
    Vis vis;
    Layout L;
    Cam m;
    PrimList pl;
    double vc[3], farc[3], zfloor, ocx, ocy, ozc, el, az;
    double minx = 1e300, maxx = -1e300, miny = 1e300, maxy = -1e300;
    double aw, ah;
    size_t k;
    int i, j, a;
    char lab[3][96], tmp[64];

    dims[0] = c->xd; dims[1] = c->yd; dims[2] = c->zd;
    for (a = 0; a < 3; a++) {
        dim_range(c, dims[a], &rr[a]);
        axis_build(c, dims[a], &rr[a], 1, 0, 0.02, 5, &ax[a]);
        snprintf(lab[a], sizeof lab[a], "%s", dlabel(c, dims[a], tmp, sizeof tmp));
    }
    vis_setup(c, &vis);
    make_layout(c, vis.cb.on, 24.0, 24.0, &L);

    az = (SIMPLE_ISFINITE(p->cam_azimuth) ? p->cam_azimuth : 45.0) * M_PI / 180.0;
    el = clampd(SIMPLE_ISFINITE(p->cam_elevation) ? p->cam_elevation : 30.0, -89.0, 89.0) * M_PI / 180.0;
    m.ca = cos(az); m.sa = sin(az); m.ce = cos(el); m.se = sin(el);
    m.persp = SIMPLE_ISFINITE(p->cam_distance) && p->cam_distance > 0.0;
    m.d = m.persp ? fmax(p->cam_distance, 2.2) : 4.0;
    m.cx = 0.0; m.cy = 0.0; m.scale = 1.0;

    for (i = 0; i < 8; i++) {
        double sx, sy, zc;
        cam_proj(&m, (i & 1) ? 1.0 : -1.0, (i & 2) ? 1.0 : -1.0, (i & 4) ? 1.0 : -1.0, &sx, &sy, &zc);
        if (sx < minx) minx = sx;
        if (sx > maxx) maxx = sx;
        if (sy < miny) miny = sy;
        if (sy > maxy) maxy = sy;
    }
    aw = fmax(L.plot.w - 140.0, 60.0);
    ah = fmax(L.plot.h - 110.0, 60.0);
    m.scale = fmin(aw / fmax(maxx - minx, 1e-6), ah / fmax(maxy - miny, 1e-6));
    m.cx = L.plot.x + 0.5 * L.plot.w - m.scale * 0.5 * (minx + maxx);
    m.cy = L.plot.y + 0.5 * L.plot.h - m.scale * 0.5 * (miny + maxy);
    {
        double zc;
        cam_proj(&m, 0.0, 0.0, 0.0, &ocx, &ocy, &zc);
        ozc = zc;
    }
    (void)ozc;

    vc[0] = m.ce * m.ca; vc[1] = m.ce * m.sa; vc[2] = m.se;
    for (a = 0; a < 3; a++) farc[a] = (vc[a] >= 0.0) ? -1.0 : 1.0;
    zfloor = farc[2];

    begin_svg(c);
    /* Back faces with optional grid */
    for (a = 0; a < 3; a++) {
        int b1 = (a + 1) % 3, b2 = (a + 2) % 3;
        static const double cs[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        fputs("<polygon points=\"", c->fp);
        for (j = 0; j < 4; j++) {
            double w[3], sx, sy, zc;
            w[a] = farc[a]; w[b1] = cs[j][0]; w[b2] = cs[j][1];
            cam_proj(&m, w[0], w[1], w[2], &sx, &sy, &zc);
            fprintf(c->fp, "%.2f,%.2f ", F(sx), F(sy));
        }
        fprintf(c->fp, "\" fill=\"%s\" stroke=\"none\"/>\n", c->th->panel);
        if (p->show_grid) {
            for (i = 0; i < ax[b1].nt; i++) {
                double f = (ax[b1].ticks[i] - ax[b1].lo) / (ax[b1].hi - ax[b1].lo);
                double w0[3], w1[3], s0x, s0y, s1x, s1y, zc;
                if (f < 0.0 || f > 1.0) continue;
                w0[a] = farc[a]; w1[a] = farc[a];
                w0[b1] = 2.0 * f - 1.0; w1[b1] = 2.0 * f - 1.0;
                w0[b2] = -1.0; w1[b2] = 1.0;
                cam_proj(&m, w0[0], w0[1], w0[2], &s0x, &s0y, &zc);
                cam_proj(&m, w1[0], w1[1], w1[2], &s1x, &s1y, &zc);
                e_line(c, s0x, s0y, s1x, s1y, c->th->grid, 1.0, 1.0, EA_DASH_SOLID);
            }
            for (i = 0; i < ax[b2].nt; i++) {
                double f = (ax[b2].ticks[i] - ax[b2].lo) / (ax[b2].hi - ax[b2].lo);
                double w0[3], w1[3], s0x, s0y, s1x, s1y, zc;
                if (f < 0.0 || f > 1.0) continue;
                w0[a] = farc[a]; w1[a] = farc[a];
                w0[b2] = 2.0 * f - 1.0; w1[b2] = 2.0 * f - 1.0;
                w0[b1] = -1.0; w1[b1] = 1.0;
                cam_proj(&m, w0[0], w0[1], w0[2], &s0x, &s0y, &zc);
                cam_proj(&m, w1[0], w1[1], w1[2], &s1x, &s1y, &zc);
                e_line(c, s0x, s0y, s1x, s1y, c->th->grid, 1.0, 1.0, EA_DASH_SOLID);
            }
        }
    }
    /* Bounding box wireframe */
    for (i = 0; i < 8; i++) {
        int bit;
        for (bit = 1; bit <= 4; bit <<= 1) {
            int q = i ^ bit;
            double s0x, s0y, s1x, s1y, zc;
            if (q < i) continue;
            cam_proj(&m, (i & 1) ? 1.0 : -1.0, (i & 2) ? 1.0 : -1.0, (i & 4) ? 1.0 : -1.0, &s0x, &s0y, &zc);
            cam_proj(&m, (q & 1) ? 1.0 : -1.0, (q & 2) ? 1.0 : -1.0, (q & 4) ? 1.0 : -1.0, &s1x, &s1y, &zc);
            e_line(c, s0x, s0y, s1x, s1y, c->th->axis, 0.9, 0.55, EA_DASH_SOLID);
        }
    }

    /* Geometry */
    memset(&pl, 0, sizeof pl);
    for (k = 0; k < p->series_count; k++) collect_series_3d(c, &m, ax, &vis, k, zfloor, &pl);
    if (pl.err) { c->err = pl.err; free(pl.v); end_svg(c); return c->err; }
    if (pl.n > 1) qsort(pl.v, pl.n, sizeof(Prim), prim_cmp);
    emit_prims(c, &pl);
    free(pl.v);

    /* Axes with ticks and labels */
    {
        double fx[3], fy[3], fz[3], bestx = 1e300, zx = 1.0, zy = 1.0;
        fx[0] = 0.0; fx[1] = -farc[1]; fx[2] = zfloor;
        fy[0] = -farc[0]; fy[1] = 0.0; fy[2] = zfloor;
        for (i = 0; i < 4; i++) {
            double ex = (i & 1) ? 1.0 : -1.0, ey = (i & 2) ? 1.0 : -1.0, sx, sy, zc;
            cam_proj(&m, ex, ey, 0.0, &sx, &sy, &zc);
            if (sx < bestx) { bestx = sx; zx = ex; zy = ey; }
        }
        fz[0] = zx; fz[1] = zy; fz[2] = 0.0;
        draw_axis3d(c, &m, &ax[0], 0, fx, ocx, ocy, lab[0]);
        draw_axis3d(c, &m, &ax[1], 1, fy, ocx, ocy, lab[1]);
        draw_axis3d(c, &m, &ax[2], 2, fz, ocx, ocy, lab[2]);
    }
    draw_right_panel(c, &L, &vis);
    end_svg(c);
    return c->err;
}

/* ========================================================================= *
 * PARALLEL COORDINATES                                                      *
 * ========================================================================= */

static int plot_max_dims(const EaPlot *p)
{
    size_t k, mx = 0;
    for (k = 0; k < p->series_count; k++)
        if (p->series[k]->dims > mx) mx = p->series[k]->dims;
    return (int)mx;
}

static int render_parallel(Ctx *c)
{
    const EaPlot *p = c->plot;
    int nd = plot_max_dims(p), d, k_i;
    int *dl;
    Axis *axs;
    Vis vis;
    Layout L;
    Box b;
    size_t k, i;
    double spacing, fs;
    char tb[64], lab[160], tmp[64];

    if (nd < 2) nd = 2;
    dl = (int *)malloc((size_t)nd * sizeof(int));
    axs = (Axis *)malloc((size_t)nd * sizeof(Axis));
    if (dl == NULL || axs == NULL) {
        free(dl); free(axs);
        c->err = EA_VIZ_ERR_ALLOC;
        return c->err;
    }
    for (d = 0; d < nd; d++) {
        Range r;
        dl[d] = (plot_max_dims(p) < 2) ? (d == 0 ? EA_CHAN_INDEX : 0) : d;
        dim_range(c, dl[d], &r);
        axis_build(c, dl[d], &r, 1, 0, 0.02, 6, &axs[d]);
    }
    vis_setup(c, &vis);
    make_layout(c, vis.cb.on, 60.0, 96.0, &L);
    L.plot.y += 46.0;
    L.plot.h = fmax(L.plot.h - 46.0, 60.0);
    L.plot.w = fmax(L.plot.w - 24.0, 60.0);
    L.rx += 0.0;
    b = L.plot;
    spacing = b.w / (double)(nd - 1);
    fs = clampd(spacing / 7.0, 7.0, 11.5);

    begin_svg(c);
    fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"%s\"/>\n",
            F(b.x - 14.0), F(b.y - 6.0), F(b.w + 28.0), F(b.h + 12.0), c->th->panel);

    for (k = 0; k < p->series_count; k++) {
        const EaSeries *s = p->series[k];
        double sop = s_op(s), alpha;
        double lw = clampd(s_lw(s) * 0.6, 0.8, 1.6);
        double *pts;
        char col[32];
        if (s->count == 0 || s->data == NULL) continue;
        alpha = clampd(14.0 / sqrt((double)s->count), 0.05, 0.85) * sop;
        pts = (double *)malloc((size_t)nd * 2 * sizeof(double));
        if (pts == NULL) { c->err = EA_VIZ_ERR_ALLOC; break; }
        for (i = 0; i < s->count; i++) {
            int cnt = 0;
            pcolor(c, &vis, s, k, i, col);
            for (d = 0; d <= nd; d++) {
                double f = NAN;
                if (d < nd) f = afrac(&axs[d], coord(s, i, dl[d]));
                if (SIMPLE_ISFINITE(f)) {
                    pts[2 * cnt] = b.x + spacing * (double)d;
                    pts[2 * cnt + 1] = b.y + (1.0 - clampd(f, 0.0, 1.0)) * b.h;
                    cnt++;
                } else {
                    if (cnt >= 2) {
                        fputs("<polyline fill=\"none\" stroke=\"", c->fp);
                        wattr(c, col);
                        fprintf(c->fp, "\" stroke-opacity=\"%.3f\" stroke-width=\"%.2f\" "
                                       "stroke-linejoin=\"round\" points=\"", alpha, lw);
                        for (k_i = 0; k_i < cnt; k_i++)
                            fprintf(c->fp, "%.1f,%.1f ", F(pts[2 * k_i]), F(pts[2 * k_i + 1]));
                        fputs("\"/>\n", c->fp);
                    }
                    cnt = 0;
                }
            }
        }
        free(pts);
    }

    for (d = 0; d < nd; d++) {
        double x = b.x + spacing * (double)d;
        int t;
        const char *anchor = "middle";
        double rot = 0.0;
        e_line(c, x, b.y, x, b.y + b.h, c->th->axis, 1.2, 1.0, EA_DASH_SOLID);
        for (t = 0; t < axs[d].nt; t++) {
            double f = (axs[d].ticks[t] - axs[d].lo) / (axs[d].hi - axs[d].lo), y;
            if (f < 0.0 || f > 1.0) continue;
            y = b.y + (1.0 - f) * b.h;
            e_line(c, x - 3.0, y, x + 3.0, y, c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
        }
        tick_text(&axs[d], axs[d].hi, tb, sizeof tb);
        e_text(c, x, b.y - 8.0, fs, "middle", c->th->text2, 0, 0.0, tb);
        tick_text(&axs[d], axs[d].lo, tb, sizeof tb);
        e_text(c, x, b.y + b.h + 8.0 + fs, fs, "middle", c->th->text2, 0, 0.0, tb);
        trunc_label(dlabel(c, dl[d], tmp, sizeof tmp), (size_t)clampd(spacing / 6.0, 6.0, 40.0), lab, sizeof lab);
        if (spacing < 80.0) { anchor = "start"; rot = -30.0; }
        e_text(c, x, b.y - 24.0, fs + 1.0, anchor, c->th->text, 1, rot, lab);
        if (spacing < 80.0) { anchor = "start"; rot = 30.0; }
        e_text(c, x, b.y + b.h + 12.0 + 2.0 * fs, fs, anchor, c->th->text2, 0, rot, lab);
    }
    draw_right_panel(c, &L, &vis);
    end_svg(c);
    free(dl);
    free(axs);
    return c->err;
}

/* ========================================================================= *
 * SCATTER-PLOT MATRIX                                                       *
 * ========================================================================= */

#define SPLOM_MAX_DIMS 10
#define SPLOM_MAX_POINTS 4000

static int render_splom(Ctx *c)
{
    const EaPlot *p = c->plot;
    int total = plot_max_dims(p), D, r, q;
    int dl[SPLOM_MAX_DIMS];
    Axis axs[SPLOM_MAX_DIMS];
    Vis vis;
    Layout L;
    double side, cell, gx, gy, fs;
    size_t k, i, nser = p->series_count;
    size_t nb;
    double *counts, maxcnt = 0.0;
    char tb[64], lab[160], tmp[64];

    D = total < 2 ? 2 : (total > SPLOM_MAX_DIMS ? SPLOM_MAX_DIMS : total);
    for (q = 0; q < D; q++) {
        Range rg;
        dl[q] = (total < 2) ? (q == 0 ? EA_CHAN_INDEX : 0) : q;
        dim_range(c, dl[q], &rg);
        axis_build(c, dl[q], &rg, 1, 0, 0.04, 4, &axs[q]);
    }
    vis_setup(c, &vis);
    make_layout(c, vis.cb.on, 76.0, 84.0, &L);
    side = fmin(L.plot.w, L.plot.h);
    cell = side / (double)D;
    gx = L.plot.x;
    gy = L.plot.y;
    fs = clampd(cell / 9.0, 7.0, 10.5);
    nb = (size_t)clampd(cell / 9.0, 6.0, 20.0);
    counts = (double *)calloc(nser * nb * (size_t)D, sizeof(double));
    if (counts == NULL) { c->err = EA_VIZ_ERR_ALLOC; return c->err; }
    for (q = 0; q < D; q++) {
        for (k = 0; k < nser; k++) {
            const EaSeries *s = p->series[k];
            double *cn = counts + ((size_t)q * nser + k) * nb;
            if (s->kind == EA_SERIES_HISTOGRAM) continue;
            for (i = 0; i < s->count; i++) {
                double f = afrac(&axs[q], coord(s, i, dl[q]));
                size_t bi;
                if (!SIMPLE_ISFINITE(f) || f < 0.0 || f > 1.0) continue;
                bi = (size_t)floor(f * (double)nb);
                if (bi >= nb) bi = nb - 1;
                cn[bi] += 1.0;
                if (cn[bi] > maxcnt) maxcnt = cn[bi];
            }
        }
    }
    (void)maxcnt;

    begin_svg(c);
    for (r = 0; r < D; r++) {
        for (q = 0; q < D; q++) {
            Box cb;
            cb.x = gx + cell * (double)q; cb.y = gy + cell * (double)r; cb.w = cell; cb.h = cell;
            fprintf(c->fp, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"%s\" "
                           "stroke=\"%s\" stroke-width=\"1\"/>\n",
                    F(cb.x), F(cb.y), F(cb.w), F(cb.h), c->th->panel, c->th->border);
            if (p->show_grid) draw_grid_xy(c, &cb, &axs[q], &axs[r], r != q);
            if (r == q) {
                double cmax = 0.0;
                for (k = 0; k < nser; k++) {
                    const double *cn = counts + ((size_t)q * nser + k) * nb;
                    size_t bi;
                    for (bi = 0; bi < nb; bi++) if (cn[bi] > cmax) cmax = cn[bi];
                }
                if (cmax <= 0.0) cmax = 1.0;
                for (k = 0; k < nser; k++) {
                    const double *cn = counts + ((size_t)q * nser + k) * nb;
                    size_t bi;
                    double bw = cell / (double)nb;
                    for (bi = 0; bi < nb; bi++) {
                        double h = cn[bi] / cmax * cell * 0.9;
                        if (h <= 0.0) continue;
                        e_rect(c, cb.x + bw * (double)bi, cb.y + cell - h, bw, h,
                               series_color(p->series[k], k), nser > 1 ? 0.55 : 0.8, c->th->panel, 0.5);
                    }
                }
            } else {
                for (k = 0; k < nser; k++) {
                    const EaSeries *s = p->series[k];
                    size_t stride = s->count > SPLOM_MAX_POINTS ? s->count / SPLOM_MAX_POINTS : 1;
                    double rad = clampd(s_mr(s, 3.0) * 0.55, 1.1, 2.4);
                    char col[32];
                    if (s->kind == EA_SERIES_HISTOGRAM) continue;
                    for (i = 0; i < s->count; i += stride) {
                        double fx = afrac(&axs[q], coord(s, i, dl[q]));
                        double fy = afrac(&axs[r], coord(s, i, dl[r]));
                        if (!SIMPLE_ISFINITE(fx) || !SIMPLE_ISFINITE(fy)) continue;
                        if (fx < 0.0 || fx > 1.0 || fy < 0.0 || fy > 1.0) continue;
                        pcolor(c, &vis, s, k, i, col);
                        e_marker(c, eff_marker(s), cb.x + fx * cell, cb.y + (1.0 - fy) * cell, rad, col,
                                 point_opacity(c, &vis, s, i) * 0.8);
                    }
                }
            }
            /* outer tick labels */
            if (r == D - 1) {
                int t;
                for (t = 0; t < axs[q].nt; t++) {
                    double f = (axs[q].ticks[t] - axs[q].lo) / (axs[q].hi - axs[q].lo);
                    if (f < 0.0 || f > 1.0) continue;
                    if ((f < 0.06 && q > 0) || (f > 0.94 && q < D - 1)) continue;
                    tick_text(&axs[q], axs[q].ticks[t], tb, sizeof tb);
                    e_line(c, cb.x + f * cell, cb.y + cell, cb.x + f * cell, cb.y + cell + 3.0,
                           c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
                    e_text(c, cb.x + f * cell, cb.y + cell + 4.0 + fs, fs, "middle", c->th->text2, 0, 0.0, tb);
                }
                trunc_label(dlabel(c, dl[q], tmp, sizeof tmp), (size_t)clampd(cell / 6.5, 5.0, 40.0), lab, sizeof lab);
                e_text(c, cb.x + 0.5 * cell, cb.y + cell + 22.0 + fs, fs + 1.5, "middle", c->th->text, 1, 0.0, lab);
            }
            if (q == 0) {
                int t;
                if (r != 0) {
                    for (t = 0; t < axs[r].nt; t++) {
                        double f = (axs[r].ticks[t] - axs[r].lo) / (axs[r].hi - axs[r].lo);
                        if (f < 0.0 || f > 1.0) continue;
                        if ((f < 0.06 && r < D - 1) || (f > 0.94 && r > 1)) continue;
                        tick_text(&axs[r], axs[r].ticks[t], tb, sizeof tb);
                        e_line(c, cb.x - 3.0, cb.y + (1.0 - f) * cell, cb.x, cb.y + (1.0 - f) * cell,
                               c->th->axis, 1.0, 1.0, EA_DASH_SOLID);
                        e_text(c, cb.x - 6.0, cb.y + (1.0 - f) * cell + 0.35 * fs, fs, "end", c->th->text2, 0, 0.0, tb);
                    }
                }
                trunc_label(dlabel(c, dl[r], tmp, sizeof tmp), (size_t)clampd(cell / 6.5, 5.0, 40.0), lab, sizeof lab);
                e_text(c, gx - 52.0, cb.y + 0.5 * cell, fs + 1.5, "middle", c->th->text, 1, -90.0, lab);
            }
        }
    }
    if (total > SPLOM_MAX_DIMS) {
        snprintf(tb, sizeof tb, "Showing first %d of %d dimensions", SPLOM_MAX_DIMS, total);
        e_text(c, gx, gy + side + 58.0, 10.5, "start", c->th->text2, 0, 0.0, tb);
    }
    draw_right_panel(c, &L, &vis);
    end_svg(c);
    free(counts);
    return c->err;
}

/* ========================================================================= *
 * PCA                                                                       *
 * ========================================================================= */

static int render_pca(Ctx *c, int oxd, int ocd, int osd, int ood)
{
    const EaPlot *orig = c->plot;
    EaPcaResult pca;
    EaPlot sp;
    EaSeries *ss = NULL;
    EaSeries **pp = NULL;
    size_t ns = orig->series_count, k, i;
    int od, rc, j;
    char tmp[64];

    (void)oxd;
    memset(&pca, 0, sizeof pca);
    rc = ea_viz_compute_pca(orig, orig->pca_dims, orig->pca_standardize, &pca);
    if (rc != EA_VIZ_OK) return rc;
    if (pca.projected == NULL || pca.out_dims < 2) {
        ea_viz_pca_free(&pca);
        return EA_VIZ_ERR_DIM;
    }
    od = pca.out_dims >= 3 ? 3 : 2;

    ss = (EaSeries *)calloc(ns, sizeof(EaSeries));
    pp = (EaSeries **)calloc(ns, sizeof(EaSeries *));
    if (ss == NULL || pp == NULL) {
        free(ss); free(pp);
        ea_viz_pca_free(&pca);
        return EA_VIZ_ERR_ALLOC;
    }
    {
        size_t off = 0;
        size_t stride = pca.out_dims;
        size_t nc = (size_t)od + 3;
        for (k = 0; k < ns; k++) {
            const EaSeries *s = orig->series[k];
            size_t base = pca.series_offsets ? pca.series_offsets[k] : off;
            ss[k] = *s;
            ss[k].dims = nc;
            ss[k].capacity = s->count;
            ss[k].data = (double *)malloc((s->count ? s->count : 1) * nc * sizeof(double));
            if (ss[k].data == NULL) { rc = EA_VIZ_ERR_ALLOC; break; }
            for (i = 0; i < s->count; i++) {
                double *row = ss[k].data + i * nc;
                for (j = 0; j < od; j++) {
                    size_t pi = base + i;
                    row[j] = (pi < pca.total_points) ? pca.projected[pi * stride + (size_t)j] : NAN;
                }
                row[od] = has_chan(ocd) ? coord(s, i, ocd) : NAN;
                row[od + 1] = has_chan(osd) ? coord(s, i, osd) : NAN;
                row[od + 2] = has_chan(ood) ? coord(s, i, ood) : NAN;
            }
            off += s->count;
            if (ss[k].kind == EA_SERIES_HISTOGRAM || ss[k].kind == EA_SERIES_BAR) ss[k].kind = EA_SERIES_SCATTER;
            if (is_grid_kind(&ss[k]) && od < 3) ss[k].kind = EA_SERIES_SCATTER;
            pp[k] = &ss[k];
        }
    }

    if (rc == EA_VIZ_OK) {
        sp = *orig;
        sp.series = pp;
        sp.series_count = ns;
        sp.series_capacity = ns;
        sp.axes = NULL;
        sp.axes_count = 0;
        sp.axes_capacity = 0;

        for (j = 0; j < od; j++) {
            double vr = pca.variance_ratio[j];
            snprintf(c->ovr[j], sizeof c->ovr[j], "PC%d (%.1f%%)", j + 1,
                     SIMPLE_ISFINITE(vr) ? vr * 100.0 : 0.0);
        }
        snprintf(c->ovr[od], sizeof c->ovr[od], "%s", dlabel(c, ocd, tmp, sizeof tmp));
        snprintf(c->ovr[od + 1], sizeof c->ovr[od + 1], "%s", dlabel(c, osd, tmp, sizeof tmp));
        snprintf(c->ovr[od + 2], sizeof c->ovr[od + 2], "%s", dlabel(c, ood, tmp, sizeof tmp));
        c->n_ovr = od + 3;
        c->synthetic = 1;
        c->plot = &sp;
        c->xd = 0; c->yd = 1; c->zd = (od >= 3) ? 2 : EA_CHAN_NONE;
        c->cd = has_chan(ocd) ? od : EA_CHAN_NONE;
        c->sd = has_chan(osd) ? od + 1 : EA_CHAN_NONE;
        c->od = has_chan(ood) ? od + 2 : EA_CHAN_NONE;
        rc = (od >= 3) ? render_3d(c) : render_xy(c);
        c->plot = orig;
    }

    for (k = 0; k < ns; k++) free(ss[k].data);
    free(ss);
    free(pp);
    ea_viz_pca_free(&pca);
    return rc;
}

/* ========================================================================= *
 * PUBLIC ENTRY POINT                                                        *
 * ========================================================================= */

static int render_all(Ctx *c)
{
    const EaPlot *p = c->plot;
    int x, y, z, col, sz, op;

    c->view = ea_viz_resolve_view(p);
    ea_viz_resolve_channels(p, c->view, &x, &y, &z, &col, &sz, &op);
    c->xd = x; c->yd = y; c->zd = z; c->cd = col; c->sd = sz; c->od = op;

    switch (c->view) {
    case EA_VIEW_3D:       return render_3d(c);
    case EA_VIEW_PARALLEL: return render_parallel(c);
    case EA_VIEW_SPLOM:    return render_splom(c);
    case EA_VIEW_PCA:      return render_pca(c, x, col, sz, op);
    case EA_VIEW_1D:
    case EA_VIEW_2D:
    case EA_VIEW_AUTO:
    default:               return render_xy(c);
    }
}

int ea_plot_save_svg(const EaPlot *plot, const char *filepath)
{
    Ctx c;
    FILE *fp;
    int rc;

    if (plot == NULL || filepath == NULL) return EA_VIZ_ERR_NULL;
    if (plot->series_count == 0) return EA_VIZ_ERR_EMPTY;
    fp = fopen(filepath, "w");
    if (fp == NULL) return EA_VIZ_ERR_IO;

    memset(&c, 0, sizeof c);
    c.fp = fp;
    c.plot = plot;
    c.th = (plot->theme == EA_THEME_DARK) ? &TH_DARK : &TH_LIGHT;
    c.W = (plot->width > 0) ? (double)plot->width : 960.0;
    c.H = (plot->height > 0) ? (double)plot->height : 600.0;
    if (c.W < 240.0) c.W = 240.0;
    if (c.H < 200.0) c.H = 200.0;

    rc = render_all(&c);
    if (ferror(fp)) rc = EA_VIZ_ERR_IO;
    if (fclose(fp) != 0 && rc == EA_VIZ_OK) rc = EA_VIZ_ERR_IO;
    return rc;
}
