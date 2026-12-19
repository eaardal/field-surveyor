#pragma once

#include "CoreMinimal.h"
#include "FGResearchTree.h"
#include "FSResearchTree.generated.h"

class UFGResearchTreeNode;

// The Field Survey tree in the MAM, open from the Field Research milestone on, with the Survey
// Station. Its nodes are the game's own node class (BPD_ResearchTreeNode), as SML asks, laid out on
// the MAM's grid: the station's upgrades on the left, the finds on the right, roughly in the order
// a game reaches their costs.
//
//   Efficient     Long-Persistence    Extractor     Slug          Crash Site       Mercer
//   Upkeep I      Phosphor            Telemetry     Signatures    Triangulation    Resonance
//      |                                  |                                           |
//   Efficient                          Remote                                     Somersloop
//   Upkeep II                          Sweep                                      Resonance
UCLASS()
class FIELDSURVEYOR_API UFSResearchTree : public UFGResearchTree
{
	GENERATED_BODY()

public:
	UFSResearchTree();

	// Its nodes, icon and unlock: game classes and art, filled in after engine init.
	static void ConfigureDefaults();

	// The game's node class, whose data is a Blueprint struct (MAMTree_NodeData_Struct).
	static constexpr const TCHAR* NodeClassPath =
		TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode.BPD_ResearchTreeNode_C");

	// Fills a node's data: its research, where it sits on the grid, the nodes it follows, and the
	// roads to the nodes that follow it (each road's tiles from beside this node to the child's).
	// False if the game's node data has changed shape.
	static bool FillNode(UFGResearchTreeNode* Node, TSubclassOf<UFGSchematic> Schematic, FIntPoint At,
	                     const TArray<FIntPoint>& Parents, const TArray<TPair<FIntPoint, TArray<FIntPoint>>>& Roads);
};
