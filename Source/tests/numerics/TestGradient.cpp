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

BoundaryConditions makeBoundaryConditions(const std::array<double, 6>& values)
{
    BoundaryConditions boundaries;
    for (std::size_t patch = 0; patch < values.size(); ++patch) {
        boundaries.set(patch, BoundaryType::Neumann, values[patch]);
    }
    return boundaries;
}

void checkGradient(const ScalarField& field, const std::array<double, 3>& expected)
{
    for (std::size_t cell = 0; cell < field.getNumber(); ++cell) {
        const auto& gradient = field.getGrad(cell);
        for (std::size_t component = 0; component < expected.size(); ++component) {
            require(
                approx(gradient[component], expected[component], 1e-9),
                "Gradient component " + std::to_string(component) +
                    " is incorrect in cell " + std::to_string(cell)
            );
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

    Gradient gradient;
    gradient.initializeLeastSquare(mesh);

    ScalarField zeroField("zero", mesh.cells.getNumber(), 0.0);
    zeroField.setBoundaryConditions(makeBoundaryConditions({0, 0, 0, 0, 0, 0}));
    Gradient::greenGauss(mesh, zeroField);
    checkGradient(zeroField, {0.0, 0.0, 0.0});
    gradient.leastSquares(mesh, zeroField);
    checkGradient(zeroField, {0.0, 0.0, 0.0});

    ScalarField linearField("linear", mesh.cells.getNumber(), 0.0);
    for (std::size_t cell = 0; cell < mesh.cells.getNumber(); ++cell) {
        const auto center = mesh.cells.getCenter(cell);
        linearField.setValue(
            cell,
            2.0 * center[0] + 3.0 * center[1] - 4.0 * center[2]
        );
    }
    linearField.setBoundaryConditions(
        makeBoundaryConditions({-2.0, 2.0, -3.0, 3.0, 4.0, -4.0})
    );

    Gradient::greenGauss(mesh, linearField);
    checkGradient(linearField, {2.0, 3.0, -4.0});
    gradient.leastSquares(mesh, linearField);
    checkGradient(linearField, {2.0, 3.0, -4.0});
}

}
