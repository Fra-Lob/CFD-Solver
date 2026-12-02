#include "TestUtils.hpp"
#include "TestConvection.cpp"
#include "TestDiffusion.cpp"
#include "TestTimeDerivative.cpp"

#include <exception>
#include <iostream>

int main() {
    
    test::SuiteReporter reporter("PROCESS TESTS");
    try {
        reporter.subgroup("Steady-state diffusion");
        reporter.run("linear Dirichlet profile with adiabatic y/z boundaries",
                     test::testDiffusion);
        reporter.subgroup("Convection");
        reporter.run("upwind and central-difference assembly",
                     test::testConvectionAssembly);
        reporter.run("linear-upwind deferred correction is conservative",
                     test::testLinearUpwindCorrection);
        reporter.run("linear-upwind correction includes outflow boundaries",
                     test::testLinearUpwindOutflowCorrection);
        reporter.subgroup("Transient diffusion");
        reporter.run("implicit time-derivative diagonal and previous-state RHS",
                     test::testTimeDerivative);
        reporter.subgroup("Runner");
        reporter.run("transient solve and timestep output filename",
                     test::testTransientSolveAndTimestampedFilename);
        reporter.run("outer-iteration summary includes solver metrics and status",
                     test::testOuterIterationSummary);
        reporter.passed();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "PROCESS TESTS stopped: " << error.what() << '\n';
        return 1;
    }
}
