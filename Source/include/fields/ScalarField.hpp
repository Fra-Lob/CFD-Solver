#pragma once

#include <array>
#include <physics/BoundaryConditions.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

class ScalarField {
private:
    std::string name_;
    std::vector<double> values_;
    std::vector<std::array<double, 3>> grad_;
    BoundaryConditions bc_;
    double diffusivity_ = 0.0;
    double initialValue_ = 0.0;

public:

// ================================================================================//
//                                  Constructor                                    //
// ================================================================================//

    ScalarField(std::string name, std::size_t nValues, double initialValue): 
        name_(std::move(name)),
        values_(nValues, initialValue),
        grad_(nValues, std::array<double, 3> {0, 0, 0}),
        initialValue_(initialValue) {}

// ================================================================================//
//                                      Getters                                    //
// ================================================================================//

    const std::string& getName() const {
        return name_;
    }

    std::size_t getNumber() const {
        return values_.size();
    }

    const double& getValue(std::size_t cellId) const {
        return values_.at(cellId);
    }

    const std::array<double, 3>& getGrad(std::size_t cellId) const {
        return grad_.at(cellId);
    }

    const BoundaryConditions& getBoundaryConditions() const {
        return bc_;
    }

    const double& getDiffusivity() const {
        return diffusivity_;
    }

    const double& getInitialValue() const {
        return initialValue_;
    }

// ================================================================================//
//                                      Setters                                    //
// ================================================================================//

    void setValue(std::size_t cellId, double value) {
        values_.at(cellId) = value;
    }

    void fill(double value) {
        std::fill(values_.begin(), values_.end(), value);
    }

    void setBoundaryConditions(const BoundaryConditions& bc) {
        bc_ = bc;
    }

    void setDiffusivity(double diffusivity) {
        diffusivity_ = diffusivity;
    }

    // ================================================================================//
    //                                     Gradient                                    //
    // ================================================================================//

    void addToGrad(std::size_t cellId, std::array<double, 3> grad) {
        grad_.at(cellId)[0] += grad[0];
        grad_.at(cellId)[1] += grad[1];
        grad_.at(cellId)[2] += grad[2];
    }

    void resetGrad() {
        std::fill(grad_.begin(), grad_.end(), 
                  std::array<double, 3> {0, 0, 0});
    }
};