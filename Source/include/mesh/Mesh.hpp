#pragma once

#include <mesh/Nodes.hpp>
#include <mesh/Faces.hpp>
#include <mesh/Cells.hpp>

class Mesh {
    std::array<double, 3> domain_{};
    double volume_ = 0;

public:
// ====================================================================//
//                            Mesh Entities                            //
// ====================================================================//
    Nodes nodes;
    Faces faces;
    Cells cells;

// ====================================================================//
//                          Getters & Setters                          //
// ====================================================================//
    void setDomain(double dim1, double dim2, double dim3) {
        domain_ = {dim1, dim2, dim3};
        volume_ = dim1 * dim2 * dim3;
    }

    const std::array<double, 3>& getDomain() const {
        return domain_;
    }

    double getVolume() const {
        return volume_;
    }

};