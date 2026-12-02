#include "fields/ScalarField.hpp"
#include "io/SimulationConfig.hpp"
#include <cstddef>
#include <process/Runner.hpp>

#include <algorithm>
#include <iomanip>

// ======================================================================================= //
//                              Output files' name managing                                //
// ======================================================================================= //
std::string SimulationRunner::timeStampedFilename(const std::string& filename, 
                                                        std::size_t  timeStep) {
    if (timeStep == 0) return filename; // stationary

    const std::filesystem::path path(filename);
    return (path.parent_path() /
           (path.stem().string() + "t" + std::to_string(timeStep) +
            path.extension().string())).string();  // <filename>t<timeStep>
}

// ======================================================================================== //
//                                 Writing .vtu and .csv                                    //
// ======================================================================================== //
void SimulationRunner::writeOutputs(const Mesh&             mesh,
                                    const SimulationConfig& config,
                                    const OutputConfig&     output,
                                          std::size_t       timeStep,
                                          bool              writeVtk,
                                          bool              writeCsv) {
    if (writeVtk) {
        VTKConverter::write(mesh, SimulationRunner::timeStampedFilename(output.fileName, timeStep), config);
    }
    if (writeCsv) {
        CSVExporter::write(mesh, config, output, timeStep);
    }
}

// ========================================================================================= //
//                                       Printing                                            //
// ========================================================================================= //
void SimulationRunner::printTitle(bool transient, std::string name, std::size_t nScalars) {
    std::cout << "|=======================================================================|"
              << "\n|                     Starting "
              << (transient ? "transient" : " steady ")
              << " simulation                     |\n"
              << "|                   '"<< name << "'                 |\n"
              << "|                        with " << nScalars
              << " scalar field(s)\n" << "                         |\n"
              << "=======================================================================|";
}

void SimulationRunner::printTimeStep(std::size_t step,
                                     std::size_t steps,
                                     bool transient,
                                     double timeStep) {
    std::cout << "\n\n";
    if (transient) {
        std::cout << "Time step " << step << " / " << steps
                  << "    (t = " << std::fixed << std::setprecision(5)
                  << step * timeStep << ")\n";
    } else {
        std::cout << "Steady-state solve\n";
    }
    std::cout << "------------------------------------------------------------------------------------------\n";
}

void SimulationRunner::printOuterSummary(
    const std::vector<ScalarField>& fields,
    const std::vector<std::vector<OuterIterationReport>>& reports) {
    std::size_t maxOuterIterations = 0;
    for (const auto& fieldReports : reports) {
        maxOuterIterations = std::max(maxOuterIterations, fieldReports.size());
    }
    if (maxOuterIterations == 0) return;

    std::cout << std::left
              << std::setw(8) << "Outer"
              << std::setw(20) << "Field"
              << std::right
              << std::setw(12) << "Inner it."
              << std::setw(20) << "Linear residual"
              << std::setw(20) << "Field change"
              << "  Status\n"
              << "------------------------------------------------------------------------------------------\n";

    for (std::size_t outer = 0; outer < maxOuterIterations; ++outer) {
        for (std::size_t field = 0; field < reports.size(); ++field) {
            if (outer >= reports[field].size()) continue;
            const auto& report = reports[field][outer];
            std::cout << std::left
                      << std::setw(8) << outer + 1
                      << std::setw(20) << fields[field].getName()
                      << std::right
                      << std::setw(12) << report.innerIterations
                      << std::setw(20) << std::scientific << std::setprecision(3)
                      << report.linearResidual
                      << std::setw(20) << report.fieldChange
                      << "  ";
            if (report.converged) {
                std::cout << "converged";
            } else if (outer + 1 == reports[field].size()) {
                std::cout << "outer limit reached";
            } else {
                std::cout << "continuing";
            }
            std::cout << '\n';
        }
    }
    std::cout << "------------------------------------------------------------------------------------------\n"
              << std::defaultfloat;
}

// ========================================================================================= //
//                                   Mean Square Error                                       //
// ========================================================================================= //
double SimulationRunner::scalarMSE(const Mesh& mesh, 
                                   const ScalarField& oldField, 
                                   const Eigen::VectorXd& newField) {
    double error = 0;
    std::size_t nCells = mesh.cells.getNumber();
    for (std::size_t cellId = 0; cellId < nCells; ++cellId) {
        double cellVolume = mesh.cells.getVolume(cellId);
        double residual = newField[static_cast<Eigen::Index>(cellId)] - 
                          oldField.getValue(cellId);
        error += cellVolume * residual * residual;       
    }
    return std::sqrt(error/mesh.getVolume());
}

// ========================================================================================= //
//                                 Solving Linear System                                     //
// ========================================================================================= //
double SimulationRunner::solve(Mesh&                                         mesh,
                               Eigen::BiCGSTAB<Eigen::SparseMatrix<double>>& solver,
                               LinearSystem&                                 system,
                               ScalarField&                                  field) {

    // A matrix initialization
    solver.compute(system.getMatrix());
    if (solver.info() != Eigen::Success) {
        throw std::runtime_error("Linear solver initialization failed");
    }

    // Initial guess based on current values (previous solution)
    double nCells = mesh.cells.getNumber();
    Eigen::VectorXd initialGuess(static_cast<Eigen::Index>(nCells));
    for (std::size_t cell = 0; cell < nCells; ++cell) {
        initialGuess[static_cast<Eigen::Index>(cell)] = field.getValue(cell);
    }

    // Solving
    const Eigen::VectorXd solution =
        solver.solveWithGuess(system.getRhs(), initialGuess);
    if (solver.info() != Eigen::Success) {
        throw std::runtime_error(
            "Linear solver did not converge for field '" + field.getName() + "'");
    }

    // Evaluate error on previous outer iteration
    double error = SimulationRunner::scalarMSE(mesh, field, solution);

    // Update values
    for (std::size_t cell = 0; cell < nCells; ++cell) {
        field.setValue(cell, solution[static_cast<Eigen::Index>(cell)]);
    }

    return error;
}
