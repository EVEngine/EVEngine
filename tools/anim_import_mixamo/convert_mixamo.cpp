#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include "animation/AnimClip.h"
#include "animation/AnimImporter.h"
#include "animation/AnimSkeleton.h"

#include <fstream>
#include <iostream>
#include <memory>
#include <string>

int main(int argc, char **argv) {
    if (argc < 3) {
        std::cerr << "usage: convert_mixamo <in.fbx> <out.anim.txt> [clipName]\n";
        return 1;
    }
    Assimp::Importer importer;
    const aiScene *scene = importer.ReadFile(
        argv[1], aiProcess_JoinIdenticalVertices | aiProcess_LimitBoneWeights);
    if (!scene) {
        std::cerr << "assimp failed: " << importer.GetErrorString() << "\n";
        return 2;
    }
    try {
        std::unique_ptr<eve::animation::AnimSkeleton> sk(eve::animation::AnimImporter::loadSkeleton(scene));
        std::unique_ptr<eve::animation::AnimClip>     clip(eve::animation::AnimImporter::loadClip(scene, sk.get(), 0));
        if (argc > 3) clip->setName(argv[3]);
        clip->setSampleRate(15.f);
        const std::string text = eve::animation::AnimImporter::exportAnimationFixtureText(sk.get(), clip.get());
        std::ofstream     out;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(argv[2]);
        out << text;
        out.close();
        std::cout << "wrote " << argv[2] << " bones=" << sk->getBoneCount()
                  << " duration=" << clip->getDuration()
                  << " bytes=" << text.size() << "\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 3;
    }
    return 0;
}
