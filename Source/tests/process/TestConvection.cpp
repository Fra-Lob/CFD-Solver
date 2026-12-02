#include "TestUtils.hpp"

#include <mesh/MeshBuilder.hpp>
#include <meshio/MeshGenerator.hpp>
#include <numerics/LinearSystem.hpp>
#include <process/Convection.hpp>

namespace test {
namespace {

Mesh makeThreeCellMesh()
{
    auto mesh = MeshGenerator::generate({3.0, 1.0, 1.0, 3, 1, 1});
    MeshBuilder::computeConnectivity(mesh);
    MeshBuilder::computeFullGeometry(mesh);
    MeshBuilder::computeBoundaryPatch(mesh);
    return mesh;
}

VectorField makeVelocity()
{
    VectorField velocity("Velocity", 3, {0.0, 0.0, 0.0});
    velocity.setValueX(1, 2.0);
    return velocity;
}

BoundaryConditions makeBoundaryConditions()
{
    BoundaryConditions boundaries;
    for (const auto patch : {
             CartesianPatch::XMin, CartesianPatch::XMax,
             CartesianPatch::YMin, CartesianPatch::YMax,
             CartesianPatch::ZMin, CartesianPatch::ZMax}) {
        boundaries.set(static_cast<std::size_t>(patch), BoundaryType::Neumann, 0.0);
    }
    return boundaries;
}

}

void testConvectionAssembly()
{
    const auto mesh = makeThreeCellMesh();
    const auto velocity = makeVelocity();
    const auto boundaries = makeBoundaryConditions();

    LinearSystem upwind(mesh.cells.getNumber());
    Convection::assemble(
        mesh, velocity, 1.0, boundaries, ConvectionScheme::Upwind, upwind
    );
    upwind.finalize();

    require(approx(upwind.getMatrix().coeff(0, 0), 1.0) &&
            approx(upwind.getMatrix().coeff(1, 0), -1.0) &&
            approx(upwind.getMatrix().coeff(1, 1), 1.0) &&
            approx(upwind.getMatrix().coeff(2, 1), -1.0),
            "Upwind flux uses the upstream cell value");

    LinearSystem central(mesh.cells.getNumber());
    Convection::assemble(
        mesh, velocity, 1.0, boundaries,
        ConvectionScheme::CentralDifference, central
    );
    central.finalize();

    require(approx(central.getMatrix().coeff(0, 0), 0.5) &&
            approx(central.getMatrix().coeff(0, 1), 0.5) &&
            approx(central.getMatrix().coeff(1, 0), -0.5) &&
            approx(central.getMatrix().coeff(1, 2), 0.5) &&
            approx(central.getMatrix().coeff(2, 1), -0.5),
            "Central difference averages the values on each internal face");
}

void testLinearUpwindCorrection()
{
    const auto mesh = makeThreeCellMesh();
    const auto velocity = makeVelocity();
    ScalarField field("C", mesh.cells.getNumber(), 0.0);
    field.addToGrad(0, {2.0, 0.0, 0.0});

    LinearSystem system(mesh.cells.getNumber());
    Convection::correctRHS(mesh, velocity, field, 1.0, system);

    require(approx(system.getRhs()[0], -1.0) &&
            approx(system.getRhs()[1], 1.0) &&
            approx(system.getRhs()[2], 0.0),
            "Internal deferred correction adds equal and opposite flux contributions");
}

void testLinearUpwindOutflowCorrection()
{
    const auto mesh = makeThreeCellMesh();
    VectorField velocity("Velocity", 3, {1.0, 0.0, 0.0});
    ScalarField field("C", mesh.cells.getNumber(), 0.0);
    field.addToGrad(2, {2.0, 0.0, 0.0});

    LinearSystem system(mesh.cells.getNumber());
    Convection::correctRHS(mesh, velocity, field, 1.0, system);

    require(approx(system.getRhs()[2], -1.0),
            "Outflow boundary correction extrapolates from its owner cell");
}

}
