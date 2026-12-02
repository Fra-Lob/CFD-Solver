#pragma once

#include <fields/ScalarField.hpp>
#include <fields/VectorField.hpp>
#include <process/Convection.hpp>

struct SimulationConfig {
    // simulation input
    std::string type;
    std::string meshFile;

    // Physics
    double density = 1.0;

    // Time
    double timeStep  = 0.0;
    std::size_t timeSteps = 0;
    
    // Solver
    double inTolerance = 0.0;
    double outTolerance = 0.0;
    std::size_t maxInIterations  = 0;
    std::size_t maxOutIterations = 0;
    ConvectionScheme convectionScheme = ConvectionScheme::Upwind;

    // Fields
     std::vector<ScalarField> scalarFields;
    VectorField velocity;

    // ============================================================= //
    //                     Setters for Methods                       //
    // ============================================================= //
    void setConvectionScheme(std::string scheme) {
        if (scheme == "Upwind") {
            convectionScheme = ConvectionScheme::Upwind;
        }
        else if (scheme == "Central Difference" || 
                 scheme == "CentralDifference") {
            convectionScheme = ConvectionScheme::CentralDifference;
        }
        else if (scheme == "Linear Upwind" || 
                 scheme == "LinearUpwind") {
            convectionScheme = ConvectionScheme::LinearUpwind;
        }
        else {
            throw std::runtime_error(
                "Selected convection scheme is not recognised");
        }
    }
};