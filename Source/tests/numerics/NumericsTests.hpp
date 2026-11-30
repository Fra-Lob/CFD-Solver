#include "TestLinearSystem.cpp"
#include "TestGradient.cpp"
#include "TestGradientConvergence.cpp"

#include <exception>
#include <iostream>

int main() {
    
    test::SuiteReporter reporter("NUMERICS TESTS");
    try {
        reporter.subgroup("Linear system");
        reporter.run("coefficient and RHS assembly, finalization and reset",
                     test::testLinearSystem);
        reporter.subgroup("Scalar-field gradient");
        reporter.run("zero and linear fields with Green-Gauss and least squares",
                     test::testGradient);
        //reporter.subgroup("Gradient convergence");
        //reporter.run("weighted RMS errors and observed orders on a nonlinear field",
        //             test::evaluateConvergence);
        reporter.passed();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "NUMERICS TESTS stopped: " << error.what() << '\n';
        return 1;
    }

}
