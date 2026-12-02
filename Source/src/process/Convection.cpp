#include <process/Convection.hpp> 

// ================================================================================ //
//                               Upwind Assembling                                  //
// ================================================================================ //
// Internal Cells
void assembleUpwind(const std::size_t   ownerId,
                    const std::size_t   neighbourId,
                    const double        coefficient,
                          LinearSystem& system) {

    system.addCoefficient(ownerId,     ownerId,     // A_PP  
                        std::max(coefficient, 0.0));   
    system.addCoefficient(ownerId,     neighbourId, // A_PN
                        std::min(coefficient, 0.0)); 
    system.addCoefficient(neighbourId, neighbourId, // A_NN
                        - std::min(coefficient, 0.0));   
    system.addCoefficient(neighbourId, ownerId,     // A_NP
                        - std::max(coefficient, 0.0));
}
// ------------------------------------------------------ //
// Boundary Cells
void assembleUpwind(const std::size_t        ownerId,
                    const double             coefficient,
                    const BoundaryCondition& condition,
                          LinearSystem&      system) {
    
    if (coefficient < 0) { // Inflow, only dirichtler
        if (condition.type != BoundaryType::Dirichlet) {
            throw std::runtime_error(
                "Using an upwind scheme, only Dirichlet conditions are possible for inflow");
        }
        system.addRHS(ownerId, - coefficient * condition.value);
    }

    else { // Outflow, we use anyway internal cell value
        system.addCoefficient(ownerId, ownerId, coefficient);
    }
}

// ================================================================================ //
//                        Central Difference Assembling                             //
// ================================================================================ //
// Internal Cells
void assembleCentralDifference(const std::size_t   ownerId,
                               const std::size_t   neighbourId,
                               const double        coefficient,
                                     LinearSystem& system) {

    system.addCoefficient(ownerId,     ownerId,     coefficient/2);                
    system.addCoefficient(ownerId,     neighbourId, coefficient/2);   
    system.addCoefficient(neighbourId, neighbourId, - coefficient/2);                   
    system.addCoefficient(neighbourId, ownerId,     - coefficient/2); 
                        
}
// -------------------------------------------------------------------------------- //
// Boundary Cells
void assembleCentralDifference(const std::size_t        ownerId,
                               const double             coefficient,
                               const double             distance,
                               const BoundaryCondition& condition,
                                     LinearSystem&      system) {

    if (condition.type == BoundaryType::Dirichlet) {
        system.addRHS(ownerId, - coefficient * condition.value);
    }
    else {
        system.addCoefficient(ownerId, ownerId, coefficient);
        system.addRHS(ownerId, - coefficient * condition.value * distance);
    }
}

// ================================================================================ //
//                                Global Assembling                                 //
// ================================================================================ //

void Convection::assemble(const Mesh&               mesh,
                          const VectorField&        velocity,
                          const double              rho,
                          const BoundaryConditions& bc,
                          const ConvectionScheme&   scheme, 
                                LinearSystem&       system) {

    std::size_t nFaces = mesh.faces.getNumber();
    for (std::size_t faceId = 0; faceId < nFaces; faceId++) {

        auto ownerId = mesh.faces.getOwner(faceId);

        // ------------------------------------------------------ //
        //                    Internal Cells                      //
        // ------------------------------------------------------ //
        if (!mesh.faces.isBoundary(faceId)) {

            auto neighbourId = mesh.faces.getNeighbor(faceId);

            // Velocity vector on the face
            double velocityX = (velocity.getValueX(ownerId) + 
                                velocity.getValueX(neighbourId)) / 2;
            double velocityY = (velocity.getValueY(ownerId) + 
                                velocity.getValueY(neighbourId)) / 2;
            double velocityZ = (velocity.getValueZ(ownerId) + 
                                velocity.getValueZ(neighbourId)) / 2;

            // Scalar product for signed flux
            double coefficient = math::scalarProduct({velocityX, velocityY, velocityZ},
                                                     mesh.faces.getAreaVector(faceId));
            coefficient *= rho;

            // Assembling
            if (scheme == ConvectionScheme::Upwind || scheme == ConvectionScheme::LinearUpwind) {
                assembleUpwind(ownerId, neighbourId, coefficient, system);
            }
            else {
                assembleCentralDifference(ownerId, neighbourId, coefficient, system);
            }
        }
        // ------------------------------------------------------ //
        //                    Boundary Cells                      //
        // ------------------------------------------------------ //
        else {

            auto condition = bc.get(mesh.faces.getBoundaryPatchId(faceId));

            // Velocity vector on the face
            double velocityX = velocity.getValueX(ownerId);
            double velocityY = velocity.getValueY(ownerId);
            double velocityZ = velocity.getValueZ(ownerId);

            // Scalar product for signed flux
            double coefficient = math::scalarProduct({velocityX, velocityY, velocityZ},
                                                     mesh.faces.getAreaVector(faceId));
            coefficient *= rho;

            // Assembling
            if (scheme == ConvectionScheme::Upwind || scheme == ConvectionScheme::LinearUpwind) {
                assembleUpwind(ownerId, coefficient, condition, system);
            }
            else {
                auto cellCenter = mesh.cells.getCenter(ownerId);
                auto faceCenter = mesh.faces.getCenter(faceId);
                double distance = math::norm(math::vectorSum(faceCenter,
                                                                math::opposite(cellCenter)));
                assembleCentralDifference(ownerId, coefficient, distance, condition, system);
            }
        }
    }
}

// ================================================================================ //
//                       Deferred Correction for Linear Upwind                      //
// ================================================================================ //

void Convection::correctRHS(const Mesh&         mesh,
                            const VectorField&  velocity,
                            const ScalarField&  field,
                            const double        rho, 
                                  LinearSystem& system) {

    std::size_t nFaces = mesh.faces.getNumber();
    for (std::size_t faceId = 0; faceId < nFaces; faceId++) {
        auto ownerId = mesh.faces.getOwner(faceId);
        auto faceCenter = mesh.faces.getCenter(faceId);
        // ------------------------------------------------------ //
        //                     Internal Cells                     //
        // ------------------------------------------------------ //
        if (!mesh.faces.isBoundary(faceId)) {

            auto neighbourId = mesh.faces.getNeighbor(faceId);

            // Velocity vector on the face
            double velocityX = (velocity.getValueX(ownerId) + 
                                velocity.getValueX(neighbourId)) / 2;
            double velocityY = (velocity.getValueY(ownerId) + 
                                velocity.getValueY(neighbourId)) / 2;
            double velocityZ = (velocity.getValueZ(ownerId) + 
                                velocity.getValueZ(neighbourId)) / 2;

            // Scalar product for signed flux
            double coefficient = math::scalarProduct({velocityX, velocityY, velocityZ},
                                                        mesh.faces.getAreaVector(faceId));
            coefficient *= rho;

            // Linear upwind correction
            std::size_t upstreamId = (coefficient >= 0) ? ownerId : neighbourId;
            std::size_t downstreamId = (coefficient < 0) ? ownerId : neighbourId;

            auto upstreamCenter = mesh.cells.getCenter(upstreamId);
            auto distance = math::vectorSum(faceCenter,
                                                     math::opposite(upstreamCenter)); 
            double linearCorrection = math::scalarProduct(field.getGrad(upstreamId), distance);

            // Update RHS
            system.addRHS(upstreamId, - coefficient * linearCorrection);
            system.addRHS(downstreamId, coefficient * linearCorrection);
        }
        // ------------------------------------------------------ //
        //               Boundary Cells (only ouflow)             //
        // ------------------------------------------------------ //
        else {
            // Velocity vector on the face
            double velocityX = velocity.getValueX(ownerId);
            double velocityY = velocity.getValueY(ownerId);
            double velocityZ = velocity.getValueZ(ownerId);
            double coefficient = math::scalarProduct({velocityX, velocityY, velocityZ},
                                                     mesh.faces.getAreaVector(faceId));
            coefficient *= rho;
            auto upstreamCenter = mesh.cells.getCenter(ownerId);
            auto distance = math::vectorSum(faceCenter,
                                                     math::opposite(upstreamCenter)); 
            double linearCorrection = math::scalarProduct(field.getGrad(ownerId), distance);

            if (coefficient >= 0) {
                system.addRHS(ownerId, - coefficient * linearCorrection);
            }
        }
    }
}