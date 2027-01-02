// Kachi Wars - hero bodies brought over from the Godot version (see header).
#include "Moba/Equipment/KWPortedBodies.h"

#include "Engine/SkeletalMesh.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

namespace KWPorted
{
	const TCHAR* const Folder = TEXT("/Game/KachiWars/Characters/Kachi/Heroes/");

	static const TMap<FName, FKWPortedBody>& All()
	{
		static const TMap<FName, FKWPortedBody> BodyTable = []
		{
			TMap<FName, FKWPortedBody> Bodies;
			if (FParse::Param(FCommandLine::Get(), TEXT("KWOldBodies")) || FParse::Param(FCommandLine::Get(), TEXT("KWClassicBodies")))
			{
				return Bodies;
			}
#include "Moba/Equipment/KWPortedBodies.inl"
			for (auto It = Bodies.CreateIterator(); It; ++It)
			{
				if (!FPackageName::DoesPackageExist(FString(Folder) + TEXT("SKM_Kachi_") + It.Key().ToString().ToLower()))
				{
					It.RemoveCurrent();
				}
			}
			return Bodies;
		}();
		return BodyTable;
	}

	const FKWPortedBody* Find(FName ClassId)
	{
		return ClassId.IsNone() ? nullptr : All().Find(ClassId);
	}

	const FKWPortedBody* FindByMesh(const USkeletalMesh* Mesh)
	{
		if (!Mesh || !Mesh->GetPathName().StartsWith(Folder))
		{
			return nullptr;
		}
		FString Id = Mesh->GetName();
		Id.RemoveFromStart(TEXT("SKM_Kachi_"));
		return Find(FName(*Id));
	}

	void FitHeight(const USkeletalMesh* Mesh, float HeightCm, float& OutScale, float& OutMinZ)
	{
		if (const FKWPortedBody* Ported = FindByMesh(Mesh))
		{
			OutScale = Ported->Scale;
			OutMinZ = 0.f;
			return;
		}
		const FBoxSphereBounds B = Mesh->GetBounds();
		OutScale = HeightCm / FMath::Max(10.f, static_cast<float>(B.BoxExtent.Z * 2.0));
		OutMinZ = static_cast<float>(B.Origin.Z - B.BoxExtent.Z);
	}
}
