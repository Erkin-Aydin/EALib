#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "viz.h"

int main()
{
    EaPlot *plot = ea_plot_create("C++17 Interop: 4D Spiral & std::vector");
    assert(plot != nullptr);

    std::vector<double> x, y, z, w;
    for (int i = 0; i < 120; ++i) {
        double t = 0.1 * i;
        x.push_back(std::cos(t));
        y.push_back(std::sin(t));
        z.push_back(0.15 * t);
        w.push_back(std::sin(0.5 * t));
    }

    const double *cols[4] = { x.data(), y.data(), z.data(), w.data() };
    EaSeries *s = ea_plot_add_nd_cols(plot, cols, x.size(), 4, EA_SERIES_LINE_MARKERS, "4D Helix");
    assert(s != nullptr);
    assert(ea_series_dims(s) == 4);
    assert(ea_series_count(s) == 120);

    const char *labels[4] = { "cos(t)", "sin(t)", "0.15 t", "sin(0.5 t)" };
    assert(ea_plot_set_dim_labels(plot, 4, labels) == EA_VIZ_OK);
    assert(ea_plot_set_colormap(plot, EA_CMAP_PLASMA) == EA_VIZ_OK);

    assert(ea_plot_save_svg(plot, "test_viz_cpp.svg") == EA_VIZ_OK);
    assert(ea_plot_save_html(plot, "test_viz_cpp.html") == EA_VIZ_OK);
    assert(ea_plot_save_csv(plot, "test_viz_cpp.csv") == EA_VIZ_OK);

    ea_plot_free(&plot);
    assert(plot == nullptr);

    std::printf("[PASS] viz C++17 interop test\n");
    return 0;
}
