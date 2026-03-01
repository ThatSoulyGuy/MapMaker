#include "rendering/AssimpLoader.hpp"

#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>

#include <QFileInfo>
#include <QDir>
#include <cstring>

// Reimplementation of aiScene::GetEmbeddedTexture for the C API
static const aiTexture* FindEmbeddedTexture(const aiScene* scene, const char* filename)
{
    if (!filename || !scene) return nullptr;

    // Check "*N" format (index reference)
    if (filename[0] == '*')
    {
        int idx = std::atoi(filename + 1);
        if (idx >= 0 && static_cast<unsigned int>(idx) < scene->mNumTextures)
            return scene->mTextures[idx];
    }

    // Search by filename match
    for (unsigned int i = 0; i < scene->mNumTextures; ++i)
    {
        const aiTexture* tex = scene->mTextures[i];
        if (std::strcmp(tex->mFilename.data, filename) == 0)
            return tex;
    }

    return nullptr;
}

LoadedModel LoadModelFromFile(const QString& filePath)
{
    LoadedModel result;

    const QByteArray pathUtf8 = filePath.toUtf8();

    const aiScene* scene = aiImportFile(
        pathUtf8.constData(),
        aiProcess_Triangulate | aiProcess_GenNormals | aiProcess_FlipUVs);

    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
    {
        if (scene) aiReleaseImport(scene);
        return result;
    }

    const QString baseDir = QFileInfo(filePath).absolutePath();
    bool firstVert = true;

    for (unsigned int m = 0; m < scene->mNumMeshes; ++m)
    {
        const aiMesh* mesh = scene->mMeshes[m];

        LoadedMeshGroup group;

        // Vertices
        for (unsigned int v = 0; v < mesh->mNumVertices; ++v)
        {
            Vertex vert;
            vert.position = QVector3D(mesh->mVertices[v].x, mesh->mVertices[v].y, mesh->mVertices[v].z);

            if (mesh->mNormals)
                vert.normal = QVector3D(mesh->mNormals[v].x, mesh->mNormals[v].y, mesh->mNormals[v].z);

            if (mesh->mTextureCoords[0])
                vert.texcoord = QVector2D(mesh->mTextureCoords[0][v].x, mesh->mTextureCoords[0][v].y);

            group.geometry.vertices.push_back(vert);

            if (firstVert)
            {
                result.aabbMin = result.aabbMax = vert.position;
                firstVert = false;
            }
            else
            {
                result.aabbMin.setX(std::min(result.aabbMin.x(), vert.position.x()));
                result.aabbMin.setY(std::min(result.aabbMin.y(), vert.position.y()));
                result.aabbMin.setZ(std::min(result.aabbMin.z(), vert.position.z()));
                result.aabbMax.setX(std::max(result.aabbMax.x(), vert.position.x()));
                result.aabbMax.setY(std::max(result.aabbMax.y(), vert.position.y()));
                result.aabbMax.setZ(std::max(result.aabbMax.z(), vert.position.z()));
            }
        }

        // Indices
        for (unsigned int f = 0; f < mesh->mNumFaces; ++f)
        {
            const aiFace& face = mesh->mFaces[f];
            for (unsigned int i = 0; i < face.mNumIndices; ++i)
                group.geometry.indices.push_back(face.mIndices[i]);
        }

        // Try to load base color texture from material
        if (mesh->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
            aiString texPath;

            if (aiGetMaterialTexture(mat, aiTextureType_DIFFUSE, 0, &texPath,
                                     nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == AI_SUCCESS)
            {
                const QString texStr = QString::fromUtf8(texPath.data);

                // Check for embedded texture
                const aiTexture* embedded = FindEmbeddedTexture(scene, texPath.data);
                if (embedded)
                {
                    if (embedded->mHeight == 0)
                    {
                        // Compressed format (PNG/JPG etc.)
                        QImage img;
                        img.loadFromData(reinterpret_cast<const uchar*>(embedded->pcData),
                                         embedded->mWidth);
                        group.baseColorTexture = img;
                    }
                    else
                    {
                        // Raw ARGB8888
                        QImage img(reinterpret_cast<const uchar*>(embedded->pcData),
                                   static_cast<int>(embedded->mWidth),
                                   static_cast<int>(embedded->mHeight),
                                   QImage::Format_ARGB32);
                        group.baseColorTexture = img.copy();
                    }
                }
                else
                {
                    // Try loading from file path relative to model directory
                    const QString fullPath = QDir(baseDir).filePath(texStr);
                    QImage img;
                    if (img.load(fullPath))
                        group.baseColorTexture = img;
                }
            }
        }

        // Fallback: light grey texture if none found
        if (group.baseColorTexture.isNull())
        {
            QImage fallback(2, 2, QImage::Format_RGBA8888);
            fallback.fill(QColor(180, 180, 180, 255));
            group.baseColorTexture = fallback;
        }

        result.groups.push_back(std::move(group));
    }

    result.valid = !firstVert;

    aiReleaseImport(scene);
    return result;
}
