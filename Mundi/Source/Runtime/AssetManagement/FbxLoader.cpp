#include "pch.h"
#include "PathUtils.h"

#include "FbxLoader.h"
#include "stb/stb_image.h"
#include "stb/stb_image_write.h"
#include "ResourceManager.h"
#include "Material.h"
#include "mikktspace.h"
#include "WindowsBinReader.h"
#include "WindowsBinWriter.h"
#include "TextureConverter.h"
#include <fbxsdk.h>
#include <filesystem>


IMPLEMENT_CLASS(UFbxLoader)

struct FVertexKey
{
	uint32 ControlPointIndex;
	FVector Normal;
	FVector4 Color;
	FVector2D UV;

	bool operator==(const FVertexKey& Other) const
	{
		return ControlPointIndex == Other.ControlPointIndex &&
			Normal == Other.Normal &&
			Color == Other.Color &&
			UV == Other.UV;
	}
};

namespace std
{
	template<>
	struct hash<FVertexKey>
	{
		// 함수 객체 정의
		size_t operator()(const FVertexKey& Key) const noexcept
		{
			auto Combine = [](size_t Seed, size_t Value) -> size_t
				{
					return Seed ^ (Value + 0x9e3779b9 + (Seed << 6) + (Seed >> 2));
				};

			// 함수 객체 생성, 호출
			size_t H = std::hash<int32>{}(Key.ControlPointIndex);
			H = Combine(H, std::hash<float>{}(Key.Normal.X));
			H = Combine(H, std::hash<float>{}(Key.Normal.Y));
			H = Combine(H, std::hash<float>{}(Key.Normal.Z));
			H = Combine(H, std::hash<float>{}(Key.UV.X));
			H = Combine(H, std::hash<float>{}(Key.UV.Y));
			H = Combine(H, std::hash<float>{}(Key.Color.X));
			H = Combine(H, std::hash<float>{}(Key.Color.Y));
			H = Combine(H, std::hash<float>{}(Key.Color.Z));
			H = Combine(H, std::hash<float>{}(Key.Color.W));
			return H;
		}
	};
}
UFbxLoader::UFbxLoader()
{
	// 메모리 관리, FbxManager 소멸시 Fbx 관련 오브젝트 모두 소멸
	SdkManager = FbxManager::Create();

}

UFbxLoader::~UFbxLoader()
{
	SdkManager->Destroy();
}

UFbxLoader& UFbxLoader::GetInstance()
{
	static UFbxLoader* FbxLoader = nullptr;
	if (!FbxLoader)
	{
		FbxLoader = ObjectFactory::NewObject<UFbxLoader>();
	}
	return *FbxLoader;
}

FbxScene* UFbxLoader::ImportFromFile(const FString& NormalizedPath)
{
	FbxScene* Scene = FbxScene::Create(SdkManager, "ImportScene");

	FbxImporter* Importer = FbxImporter::Create(SdkManager, "Importer");
	if (!Importer->Initialize(NormalizedPath.c_str()))
	{
		UE_LOG(ERROR, "[UFbxLoader::LoadFbxMeshAsset] : %s", Importer->GetStatus().GetErrorString());
		return nullptr;
	}

	Importer->Import(Scene);
	Importer->Destroy();


	FbxAxisSystem UnrealImportAxis(FbxAxisSystem::eZAxis, FbxAxisSystem::eParityEven, FbxAxisSystem::eLeftHanded);
	FbxAxisSystem SourceSetup = Scene->GetGlobalSettings().GetAxisSystem();

	FbxSystemUnit::m.ConvertScene(Scene);

	if (SourceSetup != UnrealImportAxis)
	{
		//UE_LOG("Fbx 축 변환 완료!\n");
		UnrealImportAxis.DeepConvertScene(Scene);
	}

	FbxGeometryConverter IGeometryConverter(SdkManager);
	if (IGeometryConverter.Triangulate(Scene, true))
	{
		//UE_LOG("Fbx 씬 삼각화 완료\n");
	}
	else
	{
		//UE_LOG("Fbx 씬 삼각화가 실패했습니다, 매시가 깨질 수 있습니다\n");
	}

	return Scene;
}

std::unique_ptr<FStaticMesh> UFbxLoader::LoadFbxMeshAsset(const FString& FilePath)
{
	FString NormalizedPath = NormalizePath(FilePath);

	ParentFolderPath = NormalizedPath;
	size_t Pos = ParentFolderPath.find_last_of("/");
	ParentFolderPath = ParentFolderPath.substr(0, Pos);

	std::unique_ptr <FStaticMesh> ResultMesh = std::make_unique<FStaticMesh>();

	FString CacheFilePath = ConvertDataPathToCachePath(NormalizedPath);
	if (ShouldGenerateCache(CacheFilePath, FilePath))
	{
		FbxScene* Scene = ImportFromFile(NormalizedPath);

		if (!Scene)
		{
			return nullptr;
		}

		// 머티리얼마다 갖게 될 인덱스(어차피 머티리얼 소팅을 해야하니까 머티리얼 기준으로 인덱스 버퍼를 만든다)
		// ex) 0번 머티리얼은 3, 5, 9 ...폴리곤에서 사용 1번은 2, 7, ..사용 -> 0번은 3번 폴리곤 인덱스 1,2,3, 5번 폴리곤 인덱스 6, 7, 8... 저장
		// 1번 머티리얼은 ..인덱스 저장
		TMap<FbxSurfaceMaterial*, TArray<uint32>> MaterialIndices;

		FbxNode* RootNode = Scene->GetRootNode();

		TArray<FNormalVertex> CollectedVertices;
		for (int Index = 0; Index < RootNode->GetChildCount(); Index++)
		{
			TraverseNode(*RootNode->GetChild(Index), CollectedVertices, MaterialIndices);
		}
		ResultMesh->PathFileName = NormalizedPath;

		SetTangent(CollectedVertices);

		MergeVertices(ResultMesh.get(), CollectedVertices, MaterialIndices);

		GenerateCache(ResultMesh.get(), CacheFilePath);

	}
	else
	{
		GetCacheData(ResultMesh.get(), CacheFilePath);
	}

	return ResultMesh;
}

void UFbxLoader::TraverseNode(FbxNode& Node, TArray<FNormalVertex>& CollectedVertices, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices)
{
	if (FbxNodeAttribute* Attribute = Node.GetNodeAttribute())
	{
		if (Attribute->GetAttributeType() == FbxNodeAttribute::eMesh)
		{
			CollectMeshData((FbxMesh*)Attribute, CollectedVertices, MaterialIndices);
		}
	}
	for (int Index = 0; Index < Node.GetChildCount(); Index++)
	{
		TraverseNode(*Node.GetChild(Index), CollectedVertices, MaterialIndices);
	}
}

void UFbxLoader::CollectMeshData(FbxMesh* Mesh, TArray<FNormalVertex>& CollectedVertices, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices)
{
	bool bIsAllSame = CollectMaterialData(Mesh, MaterialIndices);

	// 노드의 트랜스폼 (모델 -> 씬)
	FbxAMatrix GlobalTransform = Mesh->GetNode()->EvaluateGlobalTransform();

	FbxAMatrix PivotTransform{
		Mesh->GetNode()->GetGeometricTranslation(FbxNode::eSourcePivot),
		Mesh->GetNode()->GetGeometricRotation(FbxNode::eSourcePivot),
		Mesh->GetNode()->GetGeometricScaling(FbxNode::eSourcePivot)
	};

	FbxAMatrix ModelToScene = GlobalTransform * PivotTransform;

	FbxAMatrix InverseTranspose = ModelToScene.Inverse().Transpose();
	TArray<uint32>* Bin = nullptr;

	if (bIsAllSame)
	{
		if (Mesh->GetNode()->GetMaterialCount() > 0)
		{
			Bin = &MaterialIndices[Mesh->GetNode()->GetMaterial(0)];
		}
		else
			Bin = &MaterialIndices[nullptr];
	}
	int VertexCount = 0;
	

	for (int PolygonIndex = 0; PolygonIndex < Mesh->GetPolygonCount(); PolygonIndex++)
	{
		if (!bIsAllSame)
		{
			FbxGeometryElementMaterial* ElementMaterial = Mesh->GetElementMaterial();
			int ElementIndex = ElementMaterial->GetIndexArray().GetAt(PolygonIndex);
			Bin = &MaterialIndices[Mesh->GetNode()->GetMaterial(ElementIndex)];
		}

		int PolygonSize = Mesh->GetPolygonSize(PolygonIndex);
		for (int IndexInPolygon = 0; IndexInPolygon < PolygonSize; IndexInPolygon++)
		{
			
			FNormalVertex VertexData{};

			int ControlPointIndex = Mesh->GetPolygonVertex(PolygonIndex, IndexInPolygon);

			FbxVector4 Position = Mesh->GetControlPointAt(ControlPointIndex);
			Position.mData[3] = 1.0;
			Position = ModelToScene.MultT(Position);
			VertexData.pos = FVector(Position.mData[0], Position.mData[1], Position.mData[2]);

			if (Mesh->GetElementVertexColorCount() > 0)
			{
				// 다중 레이어. 컬러는 나중에 1번 쓸 수도 있음
				FbxGeometryElementVertexColor* ElementVertexColor = Mesh->GetElementVertexColor();

				int ColorIndex;
				// Color값이 컨트롤포인트(위치)가 같으면 모두 같은 경우
				if (ElementVertexColor->GetMappingMode() == FbxGeometryElement::eByControlPoint)
					ColorIndex = ControlPointIndex;
				// PolygonVertex인 경우(Color값이 폴리곤을 이루는 정점마다 할당된 경우).
				// 다른 경우도 있긴 한데 일단 제외
				else
					ColorIndex = VertexCount;
				
				// 참조방식이 eDirect면 DirectArray가 모든 ControlPoint 혹은 PolygonVertex에 대해 그 컬러값을 가지고 있음.
				// 중복되는 컬러값이 많으면 fbx용량이 쓸데없이 커짐. Index버퍼처럼 DirectArray에 대한 IndexArray를 만들어서 이를 해결
				if (ElementVertexColor->GetReferenceMode() == FbxGeometryElement::eIndexToDirect)
				{
					ColorIndex = ElementVertexColor->GetIndexArray().GetAt(ColorIndex);
				}
				FbxColor Color = ElementVertexColor->GetDirectArray().GetAt(ColorIndex);
				VertexData.color = FVector4(Color.mRed, Color.mGreen, Color.mBlue, Color.mAlpha);
			}

			if (Mesh->GetElementNormalCount() > 0)
			{
				FbxGeometryElementNormal* ElementVertexNormal = Mesh->GetElementNormal();
				int NormalIndex;

				if (ElementVertexNormal->GetMappingMode() == FbxGeometryElement::eByControlPoint)
					NormalIndex = ControlPointIndex;
				else
					NormalIndex = VertexCount;

				if (ElementVertexNormal->GetReferenceMode() == FbxGeometryElement::eIndexToDirect)
				{
					NormalIndex = ElementVertexNormal->GetIndexArray().GetAt(NormalIndex);
				}
				FbxVector4 Normal = ElementVertexNormal->GetDirectArray().GetAt(NormalIndex);
				Normal.mData[3] = 0.0;
				Normal = InverseTranspose.MultT(Normal);
				VertexData.normal = FVector(Normal.mData[0], Normal.mData[1], Normal.mData[2]);
			}

			if (Mesh->GetElementUVCount() > 0)
			{
				FbxGeometryElementUV* ElementVertexUV = Mesh->GetElementUV();
				int UVIndex;

				if (ElementVertexUV->GetMappingMode() == FbxGeometryElement::eByControlPoint)
					UVIndex = ControlPointIndex;
				else
					UVIndex = VertexCount;

				if (ElementVertexUV->GetReferenceMode() == FbxGeometryElement::eIndexToDirect)
				{
					UVIndex = ElementVertexUV->GetIndexArray().GetAt(UVIndex);
				}
				FbxVector2 UV = ElementVertexUV->GetDirectArray().GetAt(UVIndex);
				VertexData.tex = FVector2D(UV.mData[0], 1.0 - UV.mData[1]);
			}

			// 탄젠트는 나중에 따로 채움.중복제거도 나중에 함
			
			
			Bin->Add(CollectedVertices.Num());
			CollectedVertices.Add(VertexData);
			VertexCount++;
		}
	}
}

void UFbxLoader::MergeVertices(FStaticMesh* ResultMesh, TArray<FNormalVertex>& CollectedVertices, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices)
{
	TMap<FNormalVertex, uint32> VertexToIndexMap;
	for (auto& MaterialIndex : MaterialIndices)
	{
		for (int VertexIndex = 0; VertexIndex < MaterialIndex.second.Num(); VertexIndex++)
		{
			FNormalVertex Vertex = CollectedVertices[MaterialIndex.second[VertexIndex]];

			uint32* NewVertexIndex;
			if (NewVertexIndex = VertexToIndexMap.Find(Vertex))
			{
				MaterialIndex.second[VertexIndex] = *NewVertexIndex;
			}
			else
			{
				MaterialIndex.second[VertexIndex] = VertexToIndexMap.size();
				VertexToIndexMap.Add(Vertex, MaterialIndex.second[VertexIndex]);
				ResultMesh->Vertices.Add(Vertex);
			}
			
		}
		FGroupInfo GroupInfo;
		GroupInfo.StartIndex = ResultMesh->Indices.Num();
		GroupInfo.IndexCount = MaterialIndex.second.Num();
		GroupInfo.InitialMaterialName = MaterialIndex.first->GetName();
		ResultMesh->GroupInfos.Add(GroupInfo);
		ResultMesh->Indices.Append(MaterialIndex.second);	
	}
	ResultMesh->bHasMaterial = true;

}

void UFbxLoader::SetTangent(TArray<FNormalVertex>& CollectedVertices)
{
	SMikkTSpaceContext Context;
	SMikkTSpaceInterface Interface;

	Context.m_pUserData = &CollectedVertices;
	Context.m_pInterface = &Interface;

	Interface.m_getNumFaces = [](const SMikkTSpaceContext* pContext) -> int
		{
			return (static_cast<TArray<FNormalVertex>*>(pContext->m_pUserData))->Num() / 3;
			 
		};

	Interface.m_getNumVerticesOfFace = [](const SMikkTSpaceContext* pContext, const int iFace) -> int
		{
			return 3;
		};

	Interface.m_getNormal = [](const SMikkTSpaceContext* pContext, float fvNormOut[], const int iFace, const int iVert)
		{
			TArray<FNormalVertex>* Data = static_cast<TArray<FNormalVertex>*>(pContext->m_pUserData);
			FNormalVertex Vertex = Data->at(iFace * 3 + iVert);
			fvNormOut[0] = Vertex.normal.X;
			fvNormOut[1] = Vertex.normal.Y;
			fvNormOut[2] = Vertex.normal.Z;
		};
	Interface.m_getPosition = [](const SMikkTSpaceContext* pContext, float fvPosOut[], const int iFace, const int iVert)
		{
			TArray<FNormalVertex>* Data = static_cast<TArray<FNormalVertex>*>(pContext->m_pUserData);
			FNormalVertex Vertex = Data->at(iFace * 3 + iVert);
			fvPosOut[0] = Vertex.pos.X;
			fvPosOut[1] = Vertex.pos.Y;
			fvPosOut[2] = Vertex.pos.Z;
		};
	Interface.m_getTexCoord = [](const SMikkTSpaceContext* pContext, float fvTexcOut[], const int iFace, const int iVert)
		{
			TArray<FNormalVertex>* Data = static_cast<TArray<FNormalVertex>*>(pContext->m_pUserData);
			FNormalVertex Vertex = Data->at(iFace * 3 + iVert);
			fvTexcOut[0] = Vertex.tex.X;
			fvTexcOut[1] = Vertex.tex.Y;
		};
	Interface.m_setTSpaceBasic = [](const SMikkTSpaceContext* pContext, const float fvTangent[], const float fSign, const int iFace, const int iVert)
		{
			TArray<FNormalVertex>* Data = static_cast<TArray<FNormalVertex>*>(pContext->m_pUserData);
			FNormalVertex* Vertex = &Data->at(iFace * 3 + iVert);
			//if (std::isnan(fvTangent[0]) || std::isnan(fvTangent[1]) || std::isnan(fvTangent[2]))
			//{
			//	UE_LOG(ERROR, "Has Nan");
			//}
			//float lenSq = fvTangent[0] * fvTangent[0] + fvTangent[1] * fvTangent[1] + fvTangent[2] * fvTangent[2];
			//if (lenSq < 1e-8f)
			//{
			//	float p[3], n[3], uv[2];

			//	for (int i = 0; i < 3; i++)
			//	{
			//		pContext->m_pInterface->m_getPosition(pContext, p, iFace, i);
			//		pContext->m_pInterface->m_getNormal(pContext, n, iFace, i);
			//		pContext->m_pInterface->m_getTexCoord(pContext, uv, iFace, i);
			//		std::printf("  i%d | Pos:(%.4f, %.4f, %.4f) | N:(%.4f, %.4f, %.4f) | UV:(%.4f, %.4f)\n",
			//			i, p[0], p[1], p[2], n[0], n[1], n[2], uv[0], uv[1]);
			//	}
			//	//UE_LOG(ERROR, "Has Nan");
			//}
			Vertex->Tangent.X = fvTangent[0];
			Vertex->Tangent.Y = fvTangent[1];
			Vertex->Tangent.Z = fvTangent[2];
			Vertex->Tangent.W = fSign;
		};
	Interface.m_setTSpace = nullptr;

	genTangSpaceDefault(&Context);


}

bool UFbxLoader::CollectMaterialData(FbxMesh* Mesh, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices)
{

	auto RegisterMaterial = [&](FbxSurfaceMaterial* Material)
		{
			if (!MaterialIndices.Contains(Material))
			{
				TArray<uint32> EmptyArray;
				MaterialIndices.Add(Material, EmptyArray);
				if (Material)
				{
					ExtractMaterialData(Material);
				}
			}
		};

	bool bIsAllSame = true;

	int32 MaterialCount = Mesh->GetNode()->GetMaterialCount();

	if (MaterialCount == 0)
	{
		RegisterMaterial(nullptr);
		return true;
	}
	
	// 모델링 툴이든, 언리얼이든 한 면에 머티리얼 여러개 쓰는 경우는 이제 없다. -> 0번 레이어만 보면 됨
	if (FbxGeometryElementMaterial* ElementMaterial = Mesh->GetElementMaterial())
	{
		if (ElementMaterial->GetMappingMode() == FbxGeometryElementMaterial::eAllSame)
		{
			// 같은 메시여도 다른 머티리얼을 끼우고 싶을 수 있는데 메시에 머티리얼을 종속시키는 건 구조상 비효율적이다.
			// 버텍스 데이터는 메시에 있고 머티리얼은 노드에 있다. 서로 다른 노드가 같은 메시에 다른 머티리얼 쓸 수 있다.
			FbxSurfaceMaterial* Material = Mesh->GetNode()->GetMaterial(ElementMaterial->GetIndexArray().GetAt(0));
			RegisterMaterial(Material);
		}

		else if (ElementMaterial->GetMappingMode() == FbxGeometryElementMaterial::eByPolygon)
		{
			bIsAllSame = false;
			for (int PolygonIndex = 0; PolygonIndex < Mesh->GetPolygonCount(); PolygonIndex++)
			{
				FbxSurfaceMaterial* Material = Mesh->GetNode()->GetMaterial(ElementMaterial->GetIndexArray().GetAt(PolygonIndex));
				RegisterMaterial(Material);
			}
		}
		else
		{
			RegisterMaterial(nullptr);
		}
	}
	else
	{
		RegisterMaterial(Mesh->GetNode()->GetMaterial(0));
	}

	return bIsAllSame;
}

void UFbxLoader::ExtractMaterialData(FbxSurfaceMaterial* Material)
{
	auto GetTexturePath = [ParentFolderPath = this->ParentFolderPath](FbxProperty& Property) -> FString
		{
			if (Property.IsValid())
			{
				// FbxTexture를 세면 실시간 계산 전용 텍스처까지 뽑힘.
				if (Property.GetSrcObjectCount<FbxFileTexture>() > 0)
				{
					//0번만 쓰는 이유는 ElementMaterial과 같음
					//다중 텍스처는 엔진에서 구현하지 모델 자체에서 블렌딩 어떻게 할지까지 정보를
					//다 저장하기 어려움. 옛날엔 블렌딩 방식이 단순해서 가능했는데 요즘은 안됨.
					FbxFileTexture* Texture = Property.GetSrcObject<FbxFileTexture>(0);
					if (Texture)
					{
						return ParentFolderPath + "/" + FString(Texture->GetRelativeFileName());
					}
				}
			}
			return FString();
		};

	UMaterial* NewMaterial = NewObject<UMaterial>();

	FMaterialInfo MaterialInfo;
	MaterialInfo.MaterialName = Material->GetName();

	FbxPropertyT<FbxDouble3> Double3Prop;
	FbxPropertyT<FbxDouble> DoubleProp;

	if (Material->GetClassId().Is(FbxSurfacePhong::ClassId))
	{
		FbxSurfacePhong* SurfacePhong = (FbxSurfacePhong*)Material;

		Double3Prop = SurfacePhong->Diffuse;
		MaterialInfo.Albedo = FVector4(Double3Prop.Get()[0], Double3Prop.Get()[1], Double3Prop.Get()[2], 1.0f);

		DoubleProp = SurfacePhong->ReflectionFactor;
		MaterialInfo.Metalic = DoubleProp.Get();

		DoubleProp = SurfacePhong->Shininess;
		MaterialInfo.Roughness = 1.0f - sqrt(DoubleProp.Get())/10.0f;
		// HDR 안 써서 의미 없음
	/*	Double3Prop = SurfacePhong->Emissive;
		MaterialInfo.EmissiveColor = FVector(Double3Prop.Get()[0], Double3Prop.Get()[1], Double3Prop.Get()[2]);*/


		DoubleProp = SurfacePhong->TransparencyFactor;
		MaterialInfo.Transparency = DoubleProp.Get();
	}

	FbxProperty Property;

	Property = Material->FindProperty(FbxSurfaceMaterial::sDiffuse);
	MaterialInfo.AlbedoTextureFileName =   GetTexturePath(Property);

	Property = Material->FindProperty(FbxSurfaceMaterial::sNormalMap);
	MaterialInfo.NormalTextureFileName =   GetTexturePath(Property);

	Property = Material->FindProperty(FbxSurfaceMaterial::sReflectionFactor);
	FString MetalicTextureFileName = GetTexturePath(Property);

	Property = Material->FindProperty(FbxSurfaceMaterial::sShininess);
	FString RoughnessTextureFileName = GetTexturePath(Property);

	if (!MetalicTextureFileName.empty() || !RoughnessTextureFileName.empty())
	{
		FString PackedTextureName = ParentFolderPath +"/" + MaterialInfo.MaterialName + "_ORM_Packed";
		PackedTextureName = FTextureConverter::GetDDSCachePath(PackedTextureName);
		FTextureConverter::PackORMTexture("", RoughnessTextureFileName, MetalicTextureFileName, PackedTextureName);
		MaterialInfo.ORMTextureFileName = PackedTextureName;
	}

	Property = Material->FindProperty(FbxSurfaceMaterial::sEmissive);
	MaterialInfo.EmissiveTextureFileName =   GetTexturePath(Property);

	Property = Material->FindProperty(FbxSurfaceMaterial::sTransparencyFactor);
	FString TransparencyTextureFileName =   GetTexturePath(Property);

	if (!TransparencyTextureFileName.empty())
	{
		FString PackedTextureName = MaterialInfo.MaterialName + "_Albedo_Packed";
		PackingAlbedoOpacityTextures(MaterialInfo.AlbedoTextureFileName, TransparencyTextureFileName,PackedTextureName);
		MaterialInfo.AlbedoTextureFileName = PackedTextureName;
	}

	MaterialInfos.Add(MaterialInfo);

	UMaterial* Default = UResourceManager::GetInstance().GetDefaultMaterial();
	// 안에서 텍스처 레지스터까지 다 해줌
	NewMaterial->SetMaterialInfo(MaterialInfo);
	NewMaterial->SetShader(Default->GetShader());
	NewMaterial->SetShaderMacros(Default->GetShaderMacros());
	
	UResourceManager::GetInstance().Add<UMaterial>(MaterialInfo.MaterialName, NewMaterial);
}

void UFbxLoader::PackingORMTextures(const FString& MetalicTextureName, const FString& RoughnessTextureName, const FString& PackedTextureName)
{
	int Width = 0;
	int Height = 0;
	int Channels = 0;
	// 마지막 인자가 1이면 세 채널을 휘도 가중치로 평균내서 리턴. 알파는 버림.
	// &Channels는 원본 채널 수 리턴
	uint8_t* RoughData = RoughnessTextureName.empty() ? nullptr : stbi_load(RoughnessTextureName.c_str(), &Width, &Height, &Channels, 1);
	uint8_t* MetalicData = MetalicTextureName.empty() ? nullptr : stbi_load(MetalicTextureName.c_str(), &Width, &Height, &Channels, 1);

	TArray<uint8_t> OutData;
	// R8G8B8이 없음
	OutData.SetNum(Width * Height * 4);

	for (int Index = 0; Index < Width * Height; Index++)
	{
		OutData[Index * 4] = 255;
		uint8 data = RoughData ? RoughData[Index] : 255;
		OutData[Index * 4 + 1] = RoughData ? RoughData[Index] : 255;
		OutData[Index * 4 + 2] = MetalicData ? MetalicData[Index] : 255;
		data = MetalicData ? MetalicData[Index] : 255;
		OutData[Index * 4 + 3] = 255;
	}

	stbi_image_free(RoughData);
	stbi_image_free(MetalicData);
	
	if (!stbi_write_png(PackedTextureName.c_str(), Width, Height, 4, OutData.data(), 4))
	{
		UE_LOG(ERROR, "UFbxLoader::PackingTextures: stb_write_png failed!");
	}
}

void UFbxLoader::PackingAlbedoOpacityTextures(const FString& AlbedoTextureName, const FString& TransparencyTextureName, const FString& PackedTextureName)
{
	int Width = 0;
	int Height = 0;
	int Channels = 0;
	// 3채널인 경우 알파 255로 채워서 리턴해줌
	uint8_t* AlbedoData = stbi_load(AlbedoTextureName.c_str(), &Width, &Height, &Channels, 4);
	uint8_t* OpacityData = stbi_load(TransparencyTextureName.c_str(), &Width, &Height, &Channels, 1);

	for (int Index = 0; Index < Width * Height; Index++)
	{
		AlbedoData[Index * 4 + 3] = OpacityData[Index];
	}

	stbi_write_png(PackedTextureName.c_str(), Width, Height, 4, AlbedoData, Width * 4);
	stbi_image_free(AlbedoData);
	stbi_image_free(OpacityData);
}

void UFbxLoader::GetCacheData(FStaticMesh* ResultMesh, const FString& CacheFilePath)
{
	FWindowsBinReader Reader(CacheFilePath + ".bin");
	if (!Reader.IsOpen())
	{
		throw std::runtime_error("Failed to open bin file for reading.");
	}
	Reader << *ResultMesh;
	
	Reader.Close();

	FWindowsBinReader MatReader(CacheFilePath + ".mat.bin");
	if (!MatReader.IsOpen())
	{
		throw std::runtime_error("Failed to open Mat.bin file for reading.");
	}

	Serialization::ReadArray<FMaterialInfo>(MatReader, MaterialInfos);
	MatReader.Close();

	ResultMesh->CacheFilePath = CacheFilePath + ".bin";

	for (auto& MaterialInfo : MaterialInfos)
	{
		UMaterial* NewMaterial = NewObject<UMaterial>();

		UMaterial* Default = UResourceManager::GetInstance().GetDefaultMaterial();
		// 안에서 텍스처 레지스터까지 다 해줌
		NewMaterial->SetMaterialInfo(MaterialInfo);
		NewMaterial->SetShader(Default->GetShader());
		NewMaterial->SetShaderMacros(Default->GetShaderMacros());

		UResourceManager::GetInstance().Add<UMaterial>(MaterialInfo.MaterialName, NewMaterial);
	}
}

bool UFbxLoader::ShouldGenerateCache(const FString& CacheFilePath, const FString& FilePath)
{
	FString BinFilePath = CacheFilePath + ".bin";
	if (!fs::exists(BinFilePath) || (fs::last_write_time(BinFilePath) < fs::last_write_time(FilePath)))
	{
		return true;
	}
	return false;
}

void UFbxLoader::GenerateCache( FStaticMesh* ResultMesh, const FString& CacheFilePath)
{
	FString BinFilePath = CacheFilePath + ".bin";
	FString MatFilePath = CacheFilePath + ".mat.bin";
	// 새로운 캐시 파일(.bin) 저장
	FWindowsBinWriter Writer(BinFilePath);
	Writer << *ResultMesh;
	Writer.Close();

	FWindowsBinWriter MatWriter(MatFilePath);
	Serialization::WriteArray<FMaterialInfo>(MatWriter, MaterialInfos);
	MatWriter.Close();

}

