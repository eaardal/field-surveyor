# The link between Field Architect and Field Surveyor

This is for Field Architect's session. Field Surveyor's side is built: it is in
`Source/FieldSurveyor/Public/Infrastructure/FSFieldArchitectLink.h` and in
`AFSSurveySubsystem::PinsForFlowsheet`. Field Architect needs one new function, and may call one
of Field Surveyor's.

There is no link-time dependency: either mod loads alone. Each side offers one `UFUNCTION` on its
world subsystem that takes one `FString` of JSON and returns one. The other side finds the
subsystem by class path and calls the function through reflection.

What the player sees comes from the Field Surveyor plan. A Flowsheet Print goes into a Survey
Station's Print tray. The station lists the Flowsheet's Source nodes, and the player pins real
resource nodes to them. Field Surveyor saves the pins, and a Flowsheet never changes because of
them. Field Architect can show the pins, for example where its Source nodes are and whether their
purity matches the plan.

## 1. Describe a Flowsheet (Field Architect offers it)

Add to `AFAFlowsheetSubsystem` (class path `/Script/FieldArchitect.FAFlowsheetSubsystem`):

```cpp
// "Describe a Flowsheet", for Field Surveyor, which calls it through reflection.
UFUNCTION()
FString DescribeFlowsheet(const FString& Request);
```

Field Surveyor checks the shape: one `FString` parameter, an `FString` return, and nothing else.
Another shape counts as no function.

Request:

```json
{"version": 1, "flowsheet": "<Flowsheet id>"}
```

Answer when the Flowsheet exists:

```json
{
  "version": 1,
  "status": "described",
  "flowsheet": "<Flowsheet id>",
  "name": "Iron plates",
  "sources": [
    {
      "source": "<Source node id>",
      "resource": "/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C",
      "extractor": "/Game/FactoryGame/Buildable/Factory/MinerMK1/Build_MinerMk1.Build_MinerMk1_C",
      "extractorName": "Miner Mk.1",
      "purity": "Normal",
      "machines": 2.5,
      "rate": 150
    }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `source` | The Source node's id, as Field Architect's `NodeId` holds it. Pins keep it, so it must stay the same across saves and edits. |
| `resource` | The item's class path, `UClass::GetPathName()`: the same as Field Architect's `ItemId`. Field Surveyor uses the same ids. |
| `extractor` | The planned extractor's class path (`SourceSettings::Extractor`). |
| `extractorName` | The extractor's display name, as the player knows it. |
| `purity` | The planned node purity: `"Impure"`, `"Normal"` or `"Pure"` (`SourceSettings::NodePurity`). |
| `machines` | The extractor count the solution gives. |
| `rate` | Items per minute (m³ per minute for fluids) the Source node supplies. |

Other answers:

| `status` | When | What Field Surveyor does |
| --- | --- | --- |
| `"missing"` | Field Architect holds no such Flowsheet: it was deleted. | Drops every pin to that Flowsheet. |
| `"unavailable"` | It cannot say now: Flowsheets not loaded yet, or not on this machine. | Nothing. The pins wait. |
| `"described"` without a Source node that a pin names | The Source node was deleted from the Flowsheet. | Drops that Source node's pins. |

**Say `"missing"` only when certain.** The server asks every 5 seconds about each Flowsheet that
has pins, and a wrong `"missing"` deletes the player's pins for good. While Flowsheets are still
loading, or on a client that has not received them, answer `"unavailable"`.

Calls come from the server every 5 seconds, and also on any machine while a Survey Station's
screen is open (every 2 seconds, for the print's Flowsheet and each pinned one). Keep it cheap: an
answer from the last solution is fine.

On a client, answer from what that client holds. On a client, Field Surveyor uses the answer only
for display: it never drops pins there.

## 2. Pins for a Flowsheet (Field Surveyor offers it)

`AFSSurveySubsystem` (class path `/Script/FieldSurveyor.FSSurveySubsystem`) has:

```cpp
UFUNCTION()
FString PinsForFlowsheet(const FString& Request);
```

Request: `{"version": 1, "flowsheet": "<Flowsheet id>"}`. Answer:

```json
{
  "version": 1,
  "status": "ok",
  "flowsheet": "<Flowsheet id>",
  "revision": 17,
  "sources": [
    {
      "source": "<Source node id>",
      "nodes": [
        {
          "node": "/Game/FactoryGame/Map/GameLevel01/Persistent_Level.Persistent_Level:PersistentLevel.BP_ResourceNode123",
          "resource": "/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C",
          "kind": "ResourceNode",
          "purity": "Pure",
          "claimed": false,
          "x": 1200.0,
          "y": -3400.0
        }
      ]
    }
  ]
}
```

- **Coverage.** Only Source nodes with pins are listed, in id order, and each Source node's nodes
  are in id order too.
- **`node`.** The node actor's path name. It is the same id Field Architect's dropped claims used.
- **`kind`.** One of `"ResourceNode"`, `"ResourceWell"` (one entry for a whole well, at its
  pressurizer spot) or `"Geyser"`.
- **`x`, `y`.** World centimetres, with north at -Y.
- **Missing fields.** A pinned node that is not in the world comes with `node` alone.
- **`revision`.** It goes up with every pin change, in any Flowsheet, and is saved with the game.
  Poll it cheaply, and re-read pins only when it changes.
- **Bad requests.** A request it cannot read gets
  `{"version": 1, "status": "error", "error": "..."}`.

The subsystem is replicated to every client, pins included, so the call answers on clients too.

## Calling through reflection

```cpp
UClass* Class = FindObject<UClass>(nullptr, TEXT("/Script/FieldSurveyor.FSSurveySubsystem"));
// nullptr: Field Surveyor is not installed. Show nothing.
AActor* Survey = Class ? FirstActorOf(World, Class) : nullptr;     // TActorIterator<AActor>(World, Class)
UFunction* Function = Survey ? Survey->FindFunction(TEXT("PinsForFlowsheet")) : nullptr;
// Check: exactly two CPF_Parm properties, both FStrProperty, one of them CPF_ReturnParm.
TArray<uint8> Params;
Params.SetNumZeroed(Function->ParmsSize);
// InitializeValue_InContainer on each parameter, set the request, then:
Survey->ProcessEvent(Function, Params.GetData());
// Read the return value, then DestroyValue_InContainer on each parameter.
```

Field Surveyor's own `FFSFieldArchitectLink::CallJson` does exactly this and can be copied.

`AActor::ProcessEvent` does nothing in a world whose actors are not initialized for play. Spec
worlds need `FEditorScriptExecutionGuard` around the call; game worlds don't.

## The Flowsheet Print

Field Surveyor reads a print's Flowsheet without linking to Field Architect:
- It finds an item whose class (or a parent class) has the path
  `/Script/FieldArchitect.FAFlowsheetPrintDescriptor`.
- Then it reads the `FString` field `Flowsheet` from the item state's struct, today
  `FFAFlowsheetPrintState`.

Please keep that class path and field name. If they must change, bump the version below and say
so.

The station keeps the print item whole, with its item state, and gives the same item back.

## Purity

Pins never change a Flowsheet. When a pinned node's purity differs from the Source node's planned
purity, both mods show it. Field Surveyor shows it on the selected node ("The plan counts on
Normal; this node is Pure."). Field Architect could show it on the Source node, from the pins'
`purity`.

## Versioning

Both calls carry `"version": 1`. A side that reads a version it does not know treats the other mod
as unavailable. A change that breaks a reader bumps the version. Fields may be added without a
bump, and readers ignore fields they do not know.

## Checklist for Field Architect

Field Architect 0.1.20 (its commit 79d76b3) built the first five; its specs are
`FieldArchitect.FieldSurveyorLink`.

- [x] `DescribeFlowsheet` on `AFAFlowsheetSubsystem`, with the JSON above.
- [x] `"missing"` only for a Flowsheet known to be deleted. `"unavailable"` while not loaded.
- [x] Source node ids that stay the same across saves and edits.
- [x] A spec calling `DescribeFlowsheet` through reflection, the way Field Surveyor does.
- [x] Keep `FAFlowsheetPrintDescriptor`'s class path and the print state's `Flowsheet` field.
- [ ] Optional: read `PinsForFlowsheet` and show pins, and purity mismatches, on Source nodes.
