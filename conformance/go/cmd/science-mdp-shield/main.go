package main

import (
	"flag"
	"fmt"
	"os"

	conformance "github.com/45ck/wayrest-assurance-synthesis/conformance/go"
)

func main() {
	fixture := flag.String("fixture", "", "path to an SCP-MDP v0.2 fixture")
	flag.Parse()
	if *fixture == "" {
		fmt.Fprintln(os.Stderr, "-fixture is required")
		os.Exit(2)
	}

	report, err := conformance.VerifyMdpShieldFixture(*fixture)
	if err != nil {
		fmt.Fprintf(os.Stderr, "FAIL: %v\n", err)
		os.Exit(1)
	}

	fmt.Printf("status=%s\n", report.Status)
	fmt.Printf("immediate_only_mutant_risk=%s\n", report.ImmediateOnlyMutantRisk.RatString())
	fmt.Printf("proposed=%s\n", report.ProposedAction)
	fmt.Printf("proposed_risk=%s\n", report.ProposedRisk.RatString())
	fmt.Printf("horizon=%d\n", report.Horizon)
	fmt.Printf("continuation_assumption=%s\n", report.ContinuationAssumption)
	if report.Status == "REPLACED" {
		fmt.Printf("fallback=%s\n", report.FallbackAction)
		fmt.Printf("fallback_risk=%s\n", report.FallbackRisk.RatString())
	}
	if report.Status == "NO_ACTION_BELOW_THRESHOLD" {
		fmt.Printf("minimum_risk_action=%s\n", report.MinimumRiskAction)
		fmt.Printf("minimum_risk=%s\n", report.MinimumRisk.RatString())
	}
}
