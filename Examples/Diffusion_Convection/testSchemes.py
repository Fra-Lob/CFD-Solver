#!/usr/bin/env python3

import argparse
import csv
from dataclasses import dataclass
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np


ROOT = Path(__file__).resolve().parent
DOMAIN_LENGTH = 2.0
CSV_POINTS = 101

SCHEMES = ("Upwind", "CentralDifference", "LinearUpwind")
RESOLUTIONS = {
    "Coarse": ("Coarse1D", "CoarseResolutionLine1.csv"),
    "Middle": ("Middle1D", "MiddleResolutionLine1.csv"),
    "Fine": ("Fine1D", "FineResolutionLine1.csv"),
}
COLORS = {
    "Upwind": "tab:blue",
    "CentralDifference": "tab:orange",
    "LinearUpwind": "tab:green",
}
LINE_STYLES = {
    "Coarse": ":",
    "Middle": "--",
    "Fine": "-.",
}
DISPLAY_NAMES = {
    "Upwind": "Upwind",
    "CentralDifference": "Central Difference",
    "LinearUpwind": "Linear Upwind",
}


@dataclass
class CaseResult:
    scheme: str
    resolution: str
    cells_x: int
    x: np.ndarray
    values: np.ndarray
    analytical: np.ndarray
    global_peclet: float
    local_peclet: float
    mean_square_error: float


def read_info(path):
    values = {}
    with path.open(encoding="utf-8") as info_file:
        for line in info_file:
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            key, value = line.split("=", 1)
            values[" ".join(key.split()).lower()] = value.strip()
    return values


def read_mesh_metadata(path):
    with path.open(encoding="utf-8") as mesh_file:
        header = [next(mesh_file).split() for _ in range(3)]

    if header[0][:2] != ["CFD_MESH", "1"] or header[1][0] != "DOMAIN":
        raise ValueError(f"{path}: unsupported mesh header")
    if header[2][0] != "DIMENSIONS" or len(header[2]) < 4:
        raise ValueError(f"{path}: missing mesh dimensions")

    domain = np.asarray([float(value) for value in header[1][1:4]])
    cells_x = int(header[2][1])
    return domain, cells_x


def analytical_solution(x, length, peclet):
    if abs(peclet) < 1e-12:
        return 1.0 - x / length
    scaled_x = x / length
    return np.expm1(peclet * (scaled_x - 1.0)) / np.expm1(-peclet)


def read_profile(path):
    with path.open(newline="", encoding="utf-8") as csv_file:
        reader = csv.DictReader(csv_file)
        if reader.fieldnames != ["point", "C1"]:
            raise ValueError(
                f"{path}: expected CSV columns 'point,C1', got {reader.fieldnames}"
            )
        rows = list(reader)

    if len(rows) != CSV_POINTS:
        raise ValueError(f"{path}: expected {CSV_POINTS} samples, got {len(rows)}")

    try:
        point_numbers = np.asarray([int(row["point"]) for row in rows])
        values = np.asarray([float(row["C1"]) for row in rows])
    except (TypeError, ValueError) as error:
        raise ValueError(f"{path}: contains invalid numeric data") from error

    if not np.array_equal(point_numbers, np.arange(1, CSV_POINTS + 1)):
        raise ValueError(f"{path}: point indices must run consecutively from 1")
    if not np.all(np.isfinite(values)):
        raise ValueError(f"{path}: scalar values must be finite")
    return values


def load_case(scheme, resolution):
    directory = ROOT / scheme
    info = read_info(directory / "simulation.info")
    mesh_name, csv_name = RESOLUTIONS[resolution]
    mesh_path = directory / f"{mesh_name}.mesh"
    csv_path = directory / csv_name

    try:
        diffusivity = float(info["diffusivity"].split(",")[0])
        velocity = np.asarray(
            [float(value.strip()) for value in info["initial velocity"].split(",")]
        )
        configured_scheme = info["convection scheme"]
    except (KeyError, ValueError) as error:
        raise ValueError(f"{directory}/simulation.info: invalid physics settings") from error

    if velocity.size != 3 or not np.all(np.isfinite(velocity)):
        raise ValueError(f"{directory}/simulation.info: expected three finite velocity values")
    if not np.isclose(velocity[1], 0.0) or not np.isclose(velocity[2], 0.0):
        raise ValueError(f"{directory}/simulation.info: this comparison expects x-only flow")
    if diffusivity <= 0.0 or not np.isfinite(diffusivity):
        raise ValueError(f"{directory}/simulation.info: diffusivity must be positive")
    if " ".join(configured_scheme.split()).casefold() != DISPLAY_NAMES[scheme].casefold():
        raise ValueError(
            f"{directory}/simulation.info selects '{configured_scheme}', "
            f"not {DISPLAY_NAMES[scheme]}"
        )

    domain, cells_x = read_mesh_metadata(mesh_path)
    if not np.allclose(domain, [DOMAIN_LENGTH, 1.0, 1.0]):
        raise ValueError(f"{mesh_path}: expected a 2 x 1 x 1 domain, got {domain}")
    expected_cells = {"Coarse": 50, "Middle": 100, "Fine": 200}[resolution]
    if cells_x != expected_cells:
        raise ValueError(
            f"{mesh_path}: expected {expected_cells} x-cells, got {cells_x}"
        )

    x = np.linspace(0.0, domain[0], CSV_POINTS)
    peclet = velocity[0] * domain[0] / diffusivity
    local_peclet = abs(velocity[0]) * (domain[0] / cells_x) / diffusivity
    analytical = analytical_solution(x, domain[0], peclet)
    values = read_profile(csv_path)

    return CaseResult(
        scheme=scheme,
        resolution=resolution,
        cells_x=cells_x,
        x=x,
        values=values,
        analytical=analytical,
        global_peclet=peclet,
        local_peclet=local_peclet,
        mean_square_error=float(np.mean((values - analytical) ** 2)),
    )


def convergence_order(coarse, fine, length):
    h_coarse = length / coarse.cells_x
    h_fine = length / fine.cells_x
    coarse_error = np.sqrt(coarse.mean_square_error)
    fine_error = np.sqrt(fine.mean_square_error)
    if coarse_error <= 0.0 or fine_error <= 0.0:
        return float("nan")
    return np.log(coarse_error / fine_error) / np.log(h_coarse / h_fine)


def print_results(results):
    print(f"Analytical global Peclet number: {results[0].global_peclet:.6g}")
    print("\nNumerical cases")
    print(f"{'Scheme':<22} {'Grid':<8} {'Nx':>5} {'Pe_local':>12} {'MSE':>15}")
    print("-" * 66)
    for scheme in SCHEMES:
        for resolution in RESOLUTIONS:
            case = next(
                result for result in results
                if result.scheme == scheme and result.resolution == resolution
            )
            print(
                f"{DISPLAY_NAMES[scheme]:<22} {resolution:<8} "
                f"{case.cells_x:>5d} {case.local_peclet:>12.6g} "
                f"{case.mean_square_error:>15.6e}"
            )

    print("\nObserved solution-error orders (from RMSE = sqrt(MSE))")
    print(f"{'Scheme':<22} {'Coarse->Middle':>18} "
          f"{'Middle->Fine':>18} {'All-grid fit':>15}")
    print("-" * 76)
    for scheme in SCHEMES:
        cases = [
            next(result for result in results
                 if result.scheme == scheme and result.resolution == resolution)
            for resolution in RESOLUTIONS
        ]
        pairwise = [
            convergence_order(cases[index], cases[index + 1], DOMAIN_LENGTH)
            for index in range(2)
        ]
        h = np.asarray([DOMAIN_LENGTH / case.cells_x for case in cases])
        errors = np.sqrt([case.mean_square_error for case in cases])
        if np.all(errors > 0.0):
            fitted_order = float(np.polyfit(np.log(h), np.log(errors), 1)[0])
        else:
            fitted_order = float("nan")
        print(
            f"{DISPLAY_NAMES[scheme]:<22} {pairwise[0]:>18.4f} "
            f"{pairwise[1]:>18.4f} {fitted_order:>15.4f}"
        )


def plot_profiles(results):
    figure, axis = plt.subplots(figsize=(11, 6))
    for case in results:
        axis.plot(
            case.x,
            case.values,
            color=COLORS[case.scheme],
            linestyle=LINE_STYLES[case.resolution],
            linewidth=1.7,
            label=(
                f"{DISPLAY_NAMES[case.scheme]} {case.resolution} "
                f"(Nx={case.cells_x}, Pe_local={case.local_peclet:.3g})"
            ),
        )

    reference = results[0]
    axis.plot(
        reference.x,
        reference.analytical,
        color="black",
        linestyle="-",
        linewidth=2.2,
        label=f"Analytical (Pe={reference.global_peclet:.3g})",
    )
    axis.set(
        xlabel="x",
        ylabel="Scalar field C1",
        title="Convection scheme comparison",
        xlim=(0.0, DOMAIN_LENGTH),
    )
    axis.grid(True, which="both", alpha=0.3)
    axis.legend(fontsize=8, ncol=2)
    figure.tight_layout()
    return figure


def plot_convergence(results):
    figure, axis = plt.subplots(figsize=(8, 5))
    for scheme in SCHEMES:
        cases = sorted(
            (case for case in results if case.scheme == scheme),
            key=lambda case: case.cells_x,
        )
        axis.loglog(
            [case.cells_x for case in cases],
            [case.mean_square_error for case in cases],
            color=COLORS[scheme],
            marker="o",
            linewidth=1.8,
            label=DISPLAY_NAMES[scheme],
        )

    axis.set(
        xlabel="Number of cells in x (Nx)",
        ylabel="Mean square error",
        title="Spatial convergence by convection scheme",
    )
    axis.grid(True, which="both", alpha=0.3)
    axis.legend()
    figure.tight_layout()
    return figure


def main():
    parser = argparse.ArgumentParser(
        description="Compare convection schemes and plot their spatial convergence."
    )
    parser.add_argument(
        "--save-dir",
        type=Path,
        help="also save the generated PNG figures in this directory",
    )
    args = parser.parse_args()

    results = [
        load_case(scheme, resolution)
        for scheme in SCHEMES
        for resolution in RESOLUTIONS
    ]
    print_results(results)
    profile_figure = plot_profiles(results)
    convergence_figure = plot_convergence(results)
    if args.save_dir:
        args.save_dir.mkdir(parents=True, exist_ok=True)
        profile_path = args.save_dir / "convection-schemes.png"
        convergence_path = args.save_dir / "convection-convergence.png"
        profile_figure.savefig(profile_path, dpi=180, bbox_inches="tight")
        convergence_figure.savefig(convergence_path, dpi=180, bbox_inches="tight")
        print(f"Saved plots to:\n  {profile_path}\n  {convergence_path}")
    plt.show()


if __name__ == "__main__":
    main()