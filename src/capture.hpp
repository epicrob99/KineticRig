#pragma once
#include <cstdint>
#include <vector>

namespace kr {
// Cache the path to the skeleton root and indices, never a local transform.
// Follow live parent links before using cached addresses. A replaced ancestor
// invalidates the binding even if the immediate parent has not changed.
template<class Node>
class ParentPath {
    using Transform=decltype(Node::world);
    struct Link {Node* node;int bone;};
    std::vector<Link> links;
public:
    template<class Index> void bind(Node* parent,Node* root,Index index){
        links.clear();
        for(auto* p=parent;p&&p!=root&&links.size()<256;p=p->parent)
            links.push_back({p,index(p)});
    }
    template<class Bones>
    bool neutral(Node* parent,Node* root,const Bones& bones,Transform& out)const{
        auto* p=parent;
        int depth=0,k=0;
        for(auto link:links){
            if(p!=link.node)return false;
            ++k;
            if(link.bone>=0&&bones[link.bone].slot>=0)depth=k;
            p=p->parent;
        }
        if(p!=root)return false;
        if(!depth){out=parent->world;return true;}
        out=links[depth-1].node->parent->world;
        while(depth){
            auto link=links[--depth];
            out=out*(link.bone>=0&&bones[link.bone].slot>=0?bones[link.bone].base:link.node->local);
        }
        return true;
    }
    template<class Bones> bool covered(const Bones& bones)const{
        for(auto link:links)if(link.bone>=0&&bones[link.bone].changed)return true;
        return false;
    }
};
// All changed locals have already been written. Updating the highest
// changed ancestor also propagates unchanged intermediate transforms.
template<class Bones> int updateBranches(Bones& bones){
    int count=0;
    for(auto& b:bones)if(b.changed&&!b.path.covered(bones)){b.update();++count;}
    return count;
}
}
