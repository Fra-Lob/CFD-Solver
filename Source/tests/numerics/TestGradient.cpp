#include "TestUtils.hpp"

#include <fields/ScalarField.hpp>
#include <mesh/MeshBuilder.hpp>
#include <meshio/MeshGenerator.hpp>
#include <numerics/Gradient.hpp>

#include <array>
#include <cstddef>
#include <string>

namespace test {
namespace {

BoundaryConditions makeGradientBoundaryConditions(
    const std::array<double, 6>& values
)
{
    BoundaryConditions boundaries;
    for (std::size_t patch = 0; patch < values.size(); ++patch) {
        boundaries.set(patch, BoundaryType::Neumann, values[patch]);
    }
    return boundaries;
}

void requireGradient(const ScalarField& field,
                     const std::array<double, 3>& expected,
                     const std::string& method)
{
    for (std::size_t cell = 0; cell < field.getNumber(); ++cell) {
        const auto& gradient = field.getGrad(cell);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            require(approx(gradient[axis], expected[axis]),
                    method + " returned an incorrect gradient");
        }
    }
}

}

void testGradient()
{
    auto mesh = MeshGenerator::generate({2.0, 3.0, 4.0, 4, 3, 2});
    MeshBuilder::computeConnectivity(mesh);
    MeshBuilder::computeFullGeometry(mesh);
    MeshBuilder::computeBoundaryPatch(mesh);

    Gradient leastSquare;
    leastSquare.initializeLeastSquare(mesh);

    ScalarField zero("zero", mesh.cells.getNumber(), 0.0);
    zero.setBoundaryConditions(makeGradientBoundaryConditions({0, 0, 0, 0, 0, 0}));
    Gradient::greenGauss(mesh, zero);
    requireGradient(zero, {0, 0, 0}, "Green-Gauss on a zero field");
    leastSquare.leastSquares(mesh, zero);
    requireGradient(zero, {0, 0, 0}, "Least Squares on a zero field");

    ScalarField linear("linear", mesh.cells.getNumber(), 0.0);
    for (std::size_t cell = 0; cell < mesh.cells.getNumber(); ++cell) {
        const auto center = mesh.cells.getCenter(cell);
        linear.setValue(cell, 2.0 * center[0] + 3.0 * center[1] - 4.0 * center[2]);
    }
    linear.setBoundaryConditions(
        makeGradientBoundaryConditions({-2.0, 2.0, -3.0, 3.0, 4.0, -4.0})
    );

    Gradient::greenGauss(mesh, linear);
    requireGradient(linear, {2.0, 3.0, -4.0}, "Green-Gauss on a linear field");
    leastSquare.leastSquares(mesh, linear);
    requireGradient(linear, {2.0, 3.0, -4.0}, "Least Squares on a linear field");
}

}
