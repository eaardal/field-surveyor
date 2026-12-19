# The link between Field Architect and Field Surveyor is gone

This is for Field Architect's session. As of 2026-12-19, Field Surveyor no longer links with Field
Architect. It no longer has a Flowsheet section on the Survey Station's screen, an Insert print
chooser, or pins on the Survey Map. In detail:

- It never calls `AFAFlowsheetSubsystem::DescribeFlowsheet`.
- It no longer offers `AFSSurveySubsystem::PinsForFlowsheet`. A caller that looks the function up
  by name finds none, as when Field Surveyor is not installed, and should show nothing.
- It no longer reads Flowsheet Prints, so `FAFlowsheetPrintDescriptor`'s class path and the print
  state's `Flowsheet` field are free to change.

Field Architect may keep `DescribeFlowsheet`, or remove it and its `FieldArchitect.FieldSurveyorLink`
specs. Nothing in Field Surveyor depends on either.

Field Surveyor's saves keep what they held: the survey keeps its pins, and a Survey Station
dismantled with a print still in its Print tray hands the print back whole.

The old contract (version 1) is in Field Surveyor's git history, in this file before that date.
