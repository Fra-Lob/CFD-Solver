#pragma once

#include <array>
#include <cstddef>
#include <fields/ScalarField.hpp>
#include <mesh/Mesh.hpp>
#include <io/SimulationConfig.hpp>

#include <cmath>

class InitialConditions {
public:
    void static setInitialConditions(const Mesh& mesh,
                                      SimulationConfig& confing) {
                
        std::array<double, 3> gaussCenter = {0.6, 0.7, 0.8};
        double sigma = 0.12;
        std::size_t nCells = mesh.cells.getNumber();
        for (auto& field : confing.scalarFields) {
            if (field.getName() == "C1") {
                for (std::size_t cellId = 0; cellId < nCells; cellId++) {
                    auto cellCenter = mesh.cells.getCenter(cellId);
                    double dx = cellCenter[0] - gaussCenter[0];
                    double dy = cellCenter[1] - gaussCenter[1];
                    double dz = cellCenter[2] - gaussCenter[2];
                    double value = std::exp(-(dx*dx + dy*dy + dz*dz) / (2 * sigma*sigma));
                    field.setValue(cellId, value);
                }
            }
        }
    }

};