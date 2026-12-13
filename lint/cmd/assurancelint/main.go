package main

import (
	"flag"
	"fmt"
	"os"
	"path/filepath"

	"github.com/45ck/wayrest-assurance-synthesis/lint/internal/checker"
)

func main() {
	root := flag.String("root", ".", "repository root")
	controls := flag.String("controls", "lint/controls.json", "candidate control definitions, relative to root")
	evidence := flag.String("evidence", "research/tc14-evidence.json", "candidate evidence record, relative to root")
	flag.Parse()
	err := checker.CheckPaths(*root, filepath.Join(*root, *controls), filepath.Join(*root, *evidence))
	if err != nil {
		fmt.Fprintln(os.Stderr, "FAIL evidence lint:", err)
		os.Exit(1)
	}
	fmt.Println("PASS: evidence fields, source hashes, evidence hashes, scope and coverage (not independent certification)")
}
