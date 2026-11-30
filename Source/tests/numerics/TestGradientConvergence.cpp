#include "TestUtils.hpp"
#include "utils/Constants.hpp"

#include <fields/ScalarField.hpp>
#include <ios>
#include <mesh/MeshBuilder.hpp>
#include <meshio/MeshGenerator.hpp>
#include <numerics/Gradient.hpp>
#include <utils/Math.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <cmath>
#include <vector>
#include <iomanip>

namespace test {

    BoundaryConditions makeConvergenceBoundaryConditions(const std::array<double, 6>& values) {
        BoundaryConditions boundaries;
        for (std::size_t patch = 0; patch < values.size(); ++patch) {
            boundaries.set(patch, BoundaryType::Dirichlet, values[patch]);
        }
        return boundaries;
    }

    double msError(const Mesh& mesh, const ScalarField& field, const std::vector<std::array<double, 3>>& exactGrad) {
        double error = 0;
        double vol = 0;
        for (std::size_t cellId = 0; cellId < field.getNumber(); ++cellId) {
            double cellVolume = mesh.cells.getVolume(cellId);
            const auto& gradient = field.getGrad(cellId);
            std::array<double, 3> expected = exactGrad.at(cellId);
            double residual = math::norm(math::vectorSum(gradient, 
                                                            math::opposite(expected)));
            error += cellVolume * residual * residual;
            vol += cellVolume;        
        }
        return std::sqrt(error/vol);
    }

    std::array<double, 2> nonLinearGradient(Mesh mesh) {
        
        MeshBuilder::computeConnectivity(mesh);
        MeshBuilder::computeFullGeometry(mesh);
        MeshBuilder::computeBoundaryPatch(mesh);
        std::size_t nCells = mesh.cells.getNumber();

        Gradient gradient;
        gradient.initializeLeastSquare(mesh);

        std::vector<std::array<double, 3>> exactGrad;

        ScalarField nonLinearField("non-linear", mesh.cells.getNumber(), 0.0);
        for (std::size_t cell = 0; cell < nCells; ++cell) {
            const auto center = mesh.cells.getCenter(cell);
            nonLinearField.setValue(cell,
                std::sin(constants::PI * center[0]) * 
                    std::cos(constants::PI * (center[1] - 0.5)) * 
                    std::sin(constants::PI * center[2]));

            double exactX = (std::cos(constants::PI * center[0]) * 
                            std::cos(constants::PI * (center[1] - 0.5)) * 
                            std::sin(constants::PI * center[2])) * constants::PI;
            double exactY = (std::sin(constants::PI * center[0]) * 
                        - std::sin(constants::PI * (center[1] - 0.5)) * 
                            std::sin(constants::PI * center[2])) * constants::PI;
            double exactZ = (std::sin(constants::PI * center[0]) * 
                            std::cos(constants::PI * (center[1] - 0.5)) * 
                            std::cos(constants::PI * center[2])) * constants::PI;
            exactGrad.push_back({exactX, exactY, exactZ});
            
        }
        nonLinearField.setBoundaryConditions(
            makeConvergenceBoundaryConditions({0.0, 0, 0.0, 0.0, 0.0, 0.0})
        );


        Gradient::greenGauss(mesh, nonLinearField);
        double errGreenGauss = msError(mesh, nonLinearField, exactGrad);
        gradient.leastSquares(mesh, nonLinearField);
        double errLeastSquares = msError(mesh, nonLinearField, exactGrad);
        return {errGreenGauss, errLeastSquares};
    }

    void evaluateConvergence() {
        auto meshCoarse = MeshGenerator::generate({2.0, 2.0, 2.0, 8, 8, 8});
        auto errorsCoarse = nonLinearGradient(meshCoarse);

        auto meshMiddle = MeshGenerator::generate({2.0, 2.0, 2.0, 16, 16, 16});
        auto errorsMiddle = nonLinearGradient(meshMiddle);

        auto meshFine = MeshGenerator::generate({2.0, 2.0, 2.0, 32, 32, 32});
        auto errorsFine = nonLinearGradient(meshFine);

        std::array<double, 2> orderFirst = {std::log2(errorsCoarse[0]/errorsMiddle[0]), 
                                            std::log2(errorsCoarse[1]/errorsMiddle[1])}; 
        std::array<double, 2> orderSecond = {std::log2(errorsMiddle[0]/errorsFine[0]), 
                                             std::log2(errorsMiddle[1]/errorsFine[1])}; 
        std::array<double, 2> orderAverage = {0.5 * (orderFirst[0] + orderSecond[0]), 
                                              0.5 * (orderFirst[1] + orderSecond[1])}; 

        std::cout << "\n------------------------------------------\n";
        std::cout << "           Gradients Error                \n";
        std::cout << "------------------------------------------\n";
        std::cout << "       |  Green-Gauss    |    Least Square \n"; 
        std::cout << "Coarse |  " << std::scientific << std::setprecision(4) << errorsCoarse[0]; 
        std::cout << "     |  "   << std::scientific << std::setprecision(4) << errorsCoarse[1] << std::endl; 
        std::cout << "Middle |  " << std::scientific << std::setprecision(4) << errorsMiddle[0]; 
        std::cout << "     |  "   << std::scientific << std::setprecision(4) << errorsMiddle[1] << std::endl; 
        std::cout << "Fine   |  " << std::scientific << std::setprecision(4) << errorsFine[0]; 
        std::cout << "     |  "   << std::scientific << std::setprecision(4) << errorsFine[1] << std::endl; 
        std::cout << "------------------------------------------\n";
        std::cout << "------------------------------------------\n";
        std::cout << "          Convergence Order               \n";
        std::cout << "------------------------------------------\n";
        std::cout << "       |  Green-Gauss    |    Least Square \n"; 
        std::cout << "First  |  " << orderFirst[0]; 
        std::cout << "     |  "   << orderFirst[1]   << std::endl; 
        std::cout << "Second |  " << orderSecond[0]; 
        std::cout << "     |  "   << orderSecond[1]  << std::endl; 
        std::cout << "Average|  " << orderAverage[0]; 
        std::cout << "     |  "   << orderAverage[1] << "\n\n"; 
        

    }

}