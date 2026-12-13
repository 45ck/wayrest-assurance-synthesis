package main

import (
	"flag"
	"fmt"
	"os"
	"strings"

	conformance "github.com/45ck/wayrest-assurance-synthesis/conformance/go"
)

func main() {
	fixture := flag.String("fixture", "", "path to an SCP-TD v0.2 fixture")
	flag.Parse()
	if *fixture == "" {
		fmt.Fprintln(os.Stderr, "-fixture is required")
		os.Exit(2)
	}

	report, err := conformance.VerifyProbabilisticFixture(*fixture)
	if err != nil {
		fmt.Fprintf(os.Stderr, "FAIL: %v\n", err)
		os.Exit(1)
	}

	fmt.Printf("status=%s\n", report.Status)
	fmt.Printf("sequence=%s\n", strings.Join(report.Sequence, ","))
	fmt.Printf("total_variation=%s\n", report.TotalVariation.RatString())
	fmt.Printf("checked_sequences=%d\n", report.Checked)
}
