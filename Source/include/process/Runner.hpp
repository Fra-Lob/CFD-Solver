#pragma once    


#include <io/CSVExporter.hpp>
#include <io/VTKConverter.hpp>
#include <process/Diffusion.hpp>
#include <process/TimeDerivative.hpp>

#include <eigen3/Eigen/IterativeLinearSolvers>
#include <filesystem>
#include <iostream>

struct OuterIterationReport {
    std::size_t innerIterations;
    double linearResidual;
    double fieldChange;
    bool converged;
};

class SimulationRunner {
public:
      static std::string timeStampedFilename(const std::string& filename, 
                                                 std::size_t  timeStep);

      static void writeOutputs(const Mesh&             mesh,
                             const SimulationConfig& config,
                             const OutputConfig&     output,
                                   std::size_t       timeStep,
                                   bool              writeVtk,
                                   bool              writeCsv);

      static void printTitle(bool transient, std::string name, std::size_t nScalars);

      static void printTimeStep(std::size_t step,
                                std::size_t steps,
                                bool transient,
                                double timeStep);

      static void printOuterSummary(
          const std::vector<ScalarField>& fields,
          const std::vector<std::vector<OuterIterationReport>>& reports);

      static double scalarMSE(const Mesh& mesh, 
                              const ScalarField& oldField, 
                              const Eigen::VectorXd& newField);

      static double solve(Mesh&                                         mesh,
                          Eigen::BiCGSTAB<Eigen::SparseMatrix<double>>& solver,
                          LinearSystem&                                 system,
                          ScalarField&                                  field); 
};