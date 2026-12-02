
#include <numerics/Gradient.hpp>
#include <process/Runner.hpp>
#include <io/CaseReader.hpp>
#include <userDefined/InitialCondition.hpp>

#include <eigen3/Eigen/src/Core/Matrix.h>

int main() {
    
// ========================================================================================= //
//                                 Loading and Unpacking                                     //
// ========================================================================================= //

    auto loaded = CaseReader::load();
    Mesh&             mesh   = loaded.mesh;
    SimulationConfig& config = loaded.config;
    OutputConfig&     output = loaded.output;

// ========================================================================================= //
//                                         Setup                                             //
// ========================================================================================= //

    const std::size_t nCells = mesh.cells.getNumber();
    LinearSystem system(nCells);
    Eigen::BiCGSTAB<Eigen::SparseMatrix<double>> solver;
    solver.setTolerance(config.inTolerance);
    solver.setMaxIterations(static_cast<Eigen::Index>(config.maxInIterations));
    bool transient = config.timeSteps > 0;
    const std::size_t steps = transient ? config.timeSteps : 1;
    SimulationRunner::printTitle(steps, output.fileName, config.scalarFields.size());

    // Initial conditions
    // InitialConditions::setInitialConditions(mesh, config);

    SimulationRunner::writeOutputs(
                mesh, config, output, 0, output.writeVtk, output.writeCsv);
            std::cout << "Output written for initial configuration \n";

// ========================================================================================= //
//                                          Time Loop                                        //
// ========================================================================================= //

    for (std::size_t step = 1; step <= steps; ++step) {
        SimulationRunner::printTimeStep(step, steps, transient, config.timeStep);
        std::vector<std::vector<OuterIterationReport>> iterationReports;
        iterationReports.reserve(config.scalarFields.size());

        for (auto& field : config.scalarFields) {
            iterationReports.emplace_back();
            system.reset();

            Diffusion::assemble(mesh,
                         field.getDiffusivity(),
                            field.getBoundaryConditions(),
                             system);
                
            Convection::assemble(mesh,
                       config.velocity,
                            config.density,
                             field.getBoundaryConditions(),
                         config.convectionScheme,
                              system);

            if (transient) {
                TimeDerivative::assemble(mesh, 
                                    config.density,
                                     config.timeStep, 
                               field, 
                                      system);
            }

            // -------------------------------------------------------------------------------------- //
            // Outer Loop
            // -------------------------------------------------------------------------------------- //
            system.finalize();
            const Eigen::VectorXd baseRHS = system.getRhs();

            for (std::size_t outIter = 0; outIter < config.maxOutIterations; outIter++) {

                system.setRHS(baseRHS);
                if (config.convectionScheme == ConvectionScheme::LinearUpwind) {
                    Gradient::greenGauss(mesh, field);
                    Convection::correctRHS(mesh, 
                                  config.velocity, 
                                           field, 
                                       config.density, 
                                         system);
                }
                // Inner Loop
                double error = SimulationRunner::solve(mesh, solver, system, field);
                
                // Convergence criteria
                const bool converged = error < config.outTolerance;
                iterationReports.back().push_back({
                    static_cast<std::size_t>(solver.iterations()),
                    solver.error(),
                    error,
                    converged
                });
                if (converged || 
                    config.convectionScheme == ConvectionScheme::Upwind ||
                    config.convectionScheme == ConvectionScheme::CentralDifference) {
                    break;
                }
            }
        }

        SimulationRunner::printOuterSummary(config.scalarFields, iterationReports);

        // Writing outputs
        const bool writeVtk = output.writeVtk &&
            (!transient || step % output.vtkInterval == 0 || step == steps);
        const bool writeCsv = output.writeCsv &&
            (!transient || step % output.csvInterval == 0 || step == steps);
        if (writeVtk || writeCsv) {
            SimulationRunner::writeOutputs(
                mesh, config, output, transient ? step : 0, writeVtk, writeCsv);
            std::cout << "  Output written for "
                        << (transient ? "time step " + std::to_string(step) : "steady state") << '\n';
        }
    }
    std::cout << "Simulation completed\n";
    return 0;
}