package main

import (
	"flag"
	"fmt"
	"os"
	"strings"

	conformance "github.com/45ck/wayrest-assurance-synthesis/conformance/go"
)

func main() {
	fixture := flag.String("fixture", "", "path to a Science Compiler conformance fixture")
	flag.Parse()
	if *fixture == "" {
		fmt.Fprintln(os.Stderr, "-fixture is required")
		os.Exit(2)
	}

	report, err := conformance.VerifyFixture(*fixture)
	if err != nil {
		fmt.Fprintf(os.Stderr, "FAIL: %v\n", err)
		os.Exit(1)
	}

	fmt.Printf("status=%s\n", report.Status)
	fmt.Printf("sequence=%s\n", strings.Join(report.Sequence, ","))
	if report.Status == conformance.Distinguished {
		fmt.Printf("first_difference=%d\n", report.FirstDifference)
		fmt.Printf("direct_enumeration=%t\n", report.DirectEnumerationMatch)
		fmt.Printf("mutant_false_equivalent=%t\n", report.MutantFalseEquivalent)
	}
	fmt.Printf("checked_pairs=%d\n", report.CheckedPairs)
}
