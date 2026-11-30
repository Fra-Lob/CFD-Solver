#pragma once

#include <cstddef>
#include <mesh/Mesh.hpp>  
#include <fields/ScalarField.hpp>
#include <stdexcept>
#include <utils/Math.hpp>

#include <eigen3/Eigen/QR>

// Elements for Least Square Method
struct LSCellData {
    Eigen::Matrix<double, 3, 6> coefficients;
    std::array<std::size_t, 6> faceIds;
};

class Gradient {
    
    std::vector<LSCellData> lsData_;

public:

    // ================================================================================//
    //                            Green-Gauss Method                                   //
    // ================================================================================//

    static void greenGauss(const Mesh& mesh, ScalarField& field) {

        field.resetGrad();
        std::size_t nFaces = mesh.faces.getNumber();
        for (std::size_t faceId = 0; faceId < nFaces; faceId++) {
            std::size_t ownerId = mesh.faces.getOwner(faceId);
            std::array<double, 3> faceArea = mesh.faces.getAreaVector(faceId);

            // ------------------------------------------------------------ //
            //                         Internal cells                       //
            // ------------------------------------------------------------ //
            if(!mesh.faces.isBoundary(faceId)) {
                std::size_t neighbourId = mesh.faces.getNeighbor(faceId);
                double faceValue = 0.5 * (field.getValue(ownerId) + 
                                          field.getValue(neighbourId));

                std::array<double, 3> ownerGrad = 
                    math::productByCoefficient(faceArea, faceValue / 
                                               mesh.cells.getVolume(ownerId));
                std::array<double, 3> neighbourGrad = 
                    math::productByCoefficient(faceArea, - faceValue / 
                                               mesh.cells.getVolume(neighbourId));

                field.addToGrad(ownerId    , ownerGrad);
                field.addToGrad(neighbourId, neighbourGrad);
            }

            // ------------------------------------------------------------ //
            //                         Boundary cells                       //
            // ------------------------------------------------------------ //
            else {
                auto bc = field.getBoundaryConditions();
                auto condition = bc.get(mesh.faces.getBoundaryPatchId(faceId));

                double faceValue;

                // Dirichlet Conditions (phi_f known)
                if (condition.type == BoundaryType::Dirichlet) {
                    faceValue = condition.value;
                }

                // Neumann Conditions (phi_f = phi_P + g * d_Pf)
                if (condition.type == BoundaryType::Neumann) {

                    auto ownerCenter = mesh.cells.getCenter(ownerId);
                    auto faceCenter = mesh.faces.getCenter(faceId);
                    double distance = math::norm(math::vectorSum(ownerCenter,
                                                            math::opposite(faceCenter)));

                    faceValue = field.getValue(ownerId) + condition.value * distance;
                }

                std::array<double, 3> ownerGrad = 
                        math::productByCoefficient(faceArea, faceValue / 
                                                   mesh.cells.getVolume(ownerId));
                field.addToGrad(ownerId    , ownerGrad);
            }
        }
    }

    // ================================================================================//
    //                           Least Square Method                                   //
    // ================================================================================//

    void initializeLeastSquare(const Mesh& mesh) {

        Eigen::Matrix<double, 6, 3> d_matrix;
        d_matrix.setZero();
        lsData_.resize(mesh.cells.getNumber());
        std::size_t counter = 0;

        std::size_t nCells = mesh.cells.getNumber();
        for (std::size_t cellId = 0; cellId < nCells; cellId++) {
            auto cellCenter = mesh.cells.getCenter(cellId);
            counter = 0;

            for (std::size_t faceId: mesh.cells.getFaces(cellId)) {
                // ------------------------------------------------------------ //
                //                         Internal cells                       //
                // ------------------------------------------------------------ //
                if (!mesh.faces.isBoundary(faceId)) {
                    std::size_t ownerId     = mesh.faces.getOwner(faceId);
                    std::size_t neighbourId = mesh.faces.getNeighbor(faceId);
                    std::size_t adjacentId = (ownerId == cellId) ? neighbourId : ownerId;

                    auto adjacentCenter = mesh.cells.getCenter(adjacentId);

                    auto distance = math::vectorSum(cellCenter,
                                                             math::opposite(adjacentCenter));
                    d_matrix.row(counter) << distance[0], distance[1], distance[2];
                }

                // ------------------------------------------------------------ //
                //                         Boundary cells                       //
                // ------------------------------------------------------------ //
                else {
                    auto faceCenter = mesh.faces.getCenter(faceId);
                    auto distance = math::vectorSum(cellCenter,
                                                             math::opposite(faceCenter));
                    d_matrix.row(counter) << distance[0], distance[1], distance[2];
                }

                counter += 1;
            }

            // ------------------------------------------------------------ //
            //                Coefficient Matrix Construction               //
            // ------------------------------------------------------------ //
            auto qr = d_matrix.colPivHouseholderQr();
            if (qr.rank() < 3) {
                throw std::runtime_error("Least Squares: rank-deficient stencil");
            }

            Eigen::Matrix<double, 3, 6> c_matrix = 
                qr.solve(Eigen::Matrix<double, 6, 6>::Identity());

            lsData_[cellId].coefficients = c_matrix;
        }
    }

    void leastSquares(const Mesh& mesh, ScalarField& field) {
        field.resetGrad();

        Eigen::Matrix<double, 6, 1> d_vector;
        d_vector.setZero();
        std::size_t counter = 0;

        std::size_t nCells = mesh.cells.getNumber();
        for (std::size_t cellId = 0; cellId < nCells; cellId++) {
            double cellValue = field.getValue(cellId);
            counter = 0;

            for (std::size_t faceId: mesh.cells.getFaces(cellId)) {
                // ------------------------------------------------------------ //
                //                         Internal cells                       //
                // ------------------------------------------------------------ //
                if (!mesh.faces.isBoundary(faceId)) {
                    std::size_t ownerId     = mesh.faces.getOwner(faceId);
                    std::size_t neighbourId = mesh.faces.getNeighbor(faceId);
                    std::size_t adjacentId = (ownerId == cellId) ? neighbourId : ownerId;

                    double adjacentValue = field.getValue(adjacentId);
                    d_vector(counter) = cellValue - adjacentValue;
                }

                // ------------------------------------------------------------ //
                //                         Boundary cells                       //
                // ------------------------------------------------------------ //
                else {
                    const auto& bc = field.getBoundaryConditions();
                    auto condition = bc.get(mesh.faces.getBoundaryPatchId(faceId));

                    if (condition.type == BoundaryType::Dirichlet) {
                        d_vector[counter] = cellValue - condition.value;
                    }
                    else if (condition.type == BoundaryType::Neumann) {
                        auto cellCenter = mesh.cells.getCenter(cellId);
                        auto faceCenter = mesh.faces.getCenter(faceId);

                        double distance = math::norm(
                            math::vectorSum(cellCenter, math::opposite(faceCenter)));
                        d_vector[counter] = - condition.value * distance;
                    }
                }
                counter += 1;
            }    
        // ------------------------------------------------------------ //
        //                            Solving                           //
        // ------------------------------------------------------------ //
        Eigen::Vector3d gradient = lsData_[cellId].coefficients * d_vector;
        field.addToGrad(cellId, {gradient(0), gradient(1), gradient(2)});
        }
    }
};



                