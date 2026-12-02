#pragma once

#include <fields/VectorField.hpp>
#include <fields/ScalarField.hpp>
#include <mesh/Mesh.hpp>
#include <numerics/LinearSystem.hpp>
#include <utils/Math.hpp>

enum class ConvectionScheme {
    Upwind, 
    CentralDifference,
    LinearUpwind
};

class Convection {
public:
    static void assemble(
        const Mesh&               mesh,
        const VectorField&        velocity,
        const double              rho,
        const BoundaryConditions& bc,
        const ConvectionScheme&   scheme,
              LinearSystem&       system);

    static void correctRHS(const Mesh&         mesh,
                           const VectorField&  velocity,
                           const ScalarField&  field,
                           const double        rho, 
                                 LinearSystem& system);    
};