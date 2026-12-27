#pragma once
#include <cstdint>

namespace kr {
// One cache per skeleton capture. Siblings often share a long path through
// the spine. Only remember paths with no simulated ancestors, so a hit can
// use the engine's exact world transform. A hash collision just costs a walk.
template<class Node>
class ParentFrames {
    using Transform=decltype(Node::world);
    Node* unchanged[64]{};
    Node*& entry(Node* node){
        return unchanged[(reinterpret_cast<std::uintptr_t>(node)>>4)&63];
    }
public:
    template<class Base>
    Transform neutral(Node* parent,Node* root,Base base){
        struct Step {Node* node;const Transform* local;};
        Step chain[64];
        int n=0,depth=0;
        Node* p=parent;
        while(p&&p!=root&&n<64&&entry(p)!=p){
            auto* animated=base(p);
            chain[n++]={p,animated?animated:&p->local};
            if(animated)depth=n;
            p=p->parent;
        }
        // A truncated path may still have a moving ancestor above it.
        if(n<64)for(int i=depth;i<n;++i)entry(chain[i].node)=chain[i].node;
        if(!depth||!chain[depth-1].node->parent)return parent->world;
        auto pose=chain[depth-1].node->parent->world;
        while(depth)pose=pose*(*chain[--depth].local);
        return pose;
    }
};
}
