# EALib

EALib is an attempt of implementing algorithms and data structures purely in C. It is compiled as a static library with strict compiler warnings and high optimizations (`-O3`, `-flto`), and features parallel processing capabilities utilizing OpenMP. Artificial Intelligence is used in the testing process of the data structures and algorithmns in this library, as well as for making the implementations faster and optimized. This library is created and maintained as a hobby, so do not expect too much from it. 

## Prerequisites

Before building EALib, ensure your system has the following dependencies installed:

*   **CMake** (version 3.10 or higher)
*   **A C/C++ Compiler** supporting C11 and C++17 (e.g., GCC or Clang)
*   **OpenMP** (Required for parallelized algorithms like the MST benchmark)
*   **Boost C++ Libraries** (Required for the test suite)

## Project Structure

*   `src/` - Core C source files compiled into the static library.
*   `inc/` - Header files for the library.
*   `test/` - C and C++ source files for testing and benchmarking functionality.

## Build Instructions

EALib uses CMake for its build system. An out-of-source build (e.g., inside a `build/` directory) is recommended to keep your workspace clean.

1. Clone the repository and navigate into it:
   ```bash
   git clone https://github.com/Erkin-Aydin/EALib.git
   cd EALib
   ```

2. Create a build directory and configure the project:
   ```bash
   mkdir build
   cd build
   cmake ..
   ```

3. Compile the library and test executables:
   ```bash
   make
   ```

This will generate the `libEAlib.a` static library along with several test and benchmark executables.

## Running Benchmarks

After building, you can run the generated benchmark the implementations directly from your `build/` directory to observe performance. For instance, for sorting algorithms:

*   **Sorting Algorithms Test:**
    ```bash
    ./test_sort
    ```

## Visualization Library (`inc/viz.h`)

EALib includes a zero-dependency pure-C11 visualization module (`inc/viz.h`) for plotting **1D, 2D, 3D, and arbitrary $N$-D ($>3$D)** datasets directly from C arrays, EALib dynamic tables/records (via C11 `_Generic` dispatch), and mathematical callbacks (explicit curves, parametric curves/surfaces, heatmaps, and $N$-D scalar/vector fields).

### Backends & View Modes
*   **Interactive HTML5/Canvas (`ea_plot_save_html`)**: Generates a completely self-contained offline HTML file with zoom/pan, 3D orbit, hover $N$-D tooltips, live axis/channel remapping (`X`, `Y`, `Z`, `Color`, `Size`, `Opacity`), automatic interactive **slice & animation sliders** for $>3$D dimensions, Light/Dark themes, and PNG export.
*   **Vector SVG (`ea_plot_save_svg`)**: Publication-ready standalone SVG directly from C, including 3D camera projection with Painter's-algorithm depth sorting, Parallel Coordinates, Scatter-Plot Matrix (SPLOM), and pure-C Jacobi PCA (2D/3D).
*   **CSV Export (`ea_plot_save_csv`)**: Exports any $N$-D multi-series plot to CSV.

### Quick Example
```c
#include <math.h>
#include "viz.h"

int main(void) {
    EaPlot *plot = ea_plot_create("Trigonometric Curves");
    ea_plot_add_func(plot, sin, -6.28, 6.28, 300, "sin(x)");
    ea_plot_add_func(plot, cos, -6.28, 6.28, 300, "cos(x)");
    ea_plot_save_html(plot, "curves.html");
    ea_plot_save_svg(plot, "curves.svg");
    ea_plot_free(&plot);
    return 0;
}
```

## Linking EALib to Your Own Projects

To use EALib in your own C or C++ projects, link the generated `libEAlib.a` static library (along with `-lm` and `-fopenmp`) and ensure you include the `inc/` directory in your compiler's include path.