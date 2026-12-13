#pragma once
#include "Object.h"
#include "fbxsdk.h"

class UStaticMesh;
struct FStaticMesh;
class UFbxLoader : public UObject
{
public:

	DECLARE_CLASS(UFbxLoader, UObject)
	static UFbxLoader& GetInstance();
	UFbxLoader();

	std::unique_ptr<FStaticMesh> LoadFbxMeshAsset(const FString& FilePath);

protected:
	~UFbxLoader() override;
private:
	UFbxLoader(const UFbxLoader&) = delete;
	UFbxLoader& operator=(const UFbxLoader&) = delete;

	FbxScene* ImportFromFile(const FString& NormalizedPath);
	void TraverseNode(FbxNode& Node, TArray<FNormalVertex>& CollectedVertices, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices);
	void CollectMeshData(FbxMesh* Mesh, TArray<FNormalVertex>& CollectedVertices, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices);
	void MergeVertices(FStaticMesh* ResultMesh, TArray<FNormalVertex>& CollectedVertices, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices);
	void SetTangent(TArray<FNormalVertex>& CollectedVertices);
	// eAllSame老锭 true 府畔
	bool CollectMaterialData(FbxMesh* Mesh, TMap<FbxSurfaceMaterial*, TArray<uint32>>& MaterialIndices);
	void ExtractMaterialData(FbxSurfaceMaterial* Material);
	void PackingORMTextures(const FString& MetalicTextureName, const FString& RoughnessTextureName, const FString& PackedTextureName);
	void PackingAlbedoOpacityTextures(const FString& AlbedoTextureName, const FString& TransparencyTextureName, const FString& PackedTextureName);

	void GetCacheData(FStaticMesh* ResultMesh, const FString& CacheFilePath);

	bool ShouldGenerateCache(const FString& CacheFilePath, const FString& FilePath);

	void GenerateCache(FStaticMesh* ResultMesh, const FString& CacheFilePath);
	FbxManager* SdkManager = nullptr;

	// 后颇老 某教侩
	TArray<FMaterialInfo> MaterialInfos;
	FString ParentFolderPath;
	//
};