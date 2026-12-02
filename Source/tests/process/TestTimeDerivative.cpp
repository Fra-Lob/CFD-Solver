#include "TestUtils.hpp"

#include <mesh/MeshBuilder.hpp>
#include <meshio/MeshGenerator.hpp>
#include <numerics/LinearSystem.hpp>
#include <process/Runner.hpp>
#include <process/TimeDerivative.hpp>

#include <iostream>
#include <sstream>
#include <string>

namespace test {

void testTimeDerivative()
{
    auto mesh = MeshGenerator::generate({1.0, 1.0, 1.0, 1, 1, 1});
    MeshBuilder::computeConnectivity(mesh);
    MeshBuilder::computeFullGeometry(mesh);
    MeshBuilder::computeBoundaryPatch(mesh);

    ScalarField oldField("C", 1, 4.0);
    LinearSystem system(1);
    TimeDerivative::assemble(mesh, 2.0, 0.5, oldField, system);
    system.finalize();

    require(approx(system.getMatrix().coeff(0, 0), 4.0),
            "Time derivative adds rho*volume/dt to the diagonal");
    require(approx(system.getRhs()[0], 16.0),
            "Time derivative adds the previous field to the RHS");
}

void testTransientSolveAndTimestampedFilename()
{
    auto mesh = MeshGenerator::generate({1.0, 1.0, 1.0, 1, 1, 1});
    MeshBuilder::computeConnectivity(mesh);
    MeshBuilder::computeFullGeometry(mesh);
    MeshBuilder::computeBoundaryPatch(mesh);

    ScalarField field("constant", 1, 7.0);
    LinearSystem system(1);
    TimeDerivative::assemble(mesh, 1.0, 0.25, field, system);
    system.finalize();

    Eigen::BiCGSTAB<Eigen::SparseMatrix<double>> solver;
    solver.setTolerance(1e-12);
    solver.setMaxIterations(100);
    const double change = SimulationRunner::solve(mesh, solver, system, field);

    require(approx(field.getValue(0), 7.0),
            "Implicit transient solve preserves a constant field");
    require(approx(change, 0.0),
            "Unchanged transient field reports zero field change");
    require(SimulationRunner::timeStampedFilename("sample.vtu", 0) == "sample.vtu",
            "Steady output keeps its base filename");
    require(SimulationRunner::timeStampedFilename("sample.vtu", 3) == "samplet3.vtu",
            "Transient output includes the timestep in its filename");
}

void testOuterIterationSummary()
{
    const std::vector<ScalarField> fields{ScalarField("C1", 1, 0.0)};
    const std::vector<std::vector<OuterIterationReport>> reports{
        {{3, 1e-12, 0.25, false}}
    };

    std::ostringstream captured;
    const auto oldBuffer = std::cout.rdbuf(captured.rdbuf());
    const auto oldFlags = std::cout.flags();
    const auto oldPrecision = std::cout.precision();
    SimulationRunner::printOuterSummary(fields, reports);
    std::cout.rdbuf(oldBuffer);
    std::cout.flags(oldFlags);
    std::cout.precision(oldPrecision);

    require(captured.str().find("Linear residual") != std::string::npos,
            "Outer-iteration summary prints the linear residual column");
    require(captured.str().find("C1") != std::string::npos,
            "Outer-iteration summary identifies the scalar field");
    require(captured.str().find("outer limit reached") != std::string::npos,
            "Outer-iteration summary reports a reached iteration limit");
}

}
