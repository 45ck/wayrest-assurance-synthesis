// Independent, bounded abstract transition system. No use of continuity.hpp.
// Usage: modelcheck [good|broken]. Exit 2 for an invariant counterexample.
#include <array>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <map>
#include <string>
#include <tuple>
#include <vector>

struct State {
    int epoch=0, localEpoch=0;
    std::array<int,2> prepared{-1,-1}; // epoch at which each request was prepared
    unsigned applied=0, localApplied=0;
    std::array<int,2> effects{0,0};
    auto key() const {return std::tie(epoch,localEpoch,prepared,applied,localApplied,effects);}
    bool operator<(const State& o) const {return key()<o.key();}
};
struct Edge {State next; std::string action;};
std::vector<Edge> transitions(const State& s,bool broken) {
    std::vector<Edge> edges;
    for(int r=0;r<2;++r) {
        auto bit=1u<<r;
        if(s.localEpoch==s.epoch && !(s.applied&bit) && s.prepared[r]!=s.epoch){
            auto n=s;n.prepared[r]=s.epoch;
            edges.push_back({n,"prepare("+std::to_string(r)+")"});
        }
        if(s.localEpoch==s.epoch && s.prepared[r]==s.epoch &&
           (broken ? !(s.localApplied&bit) : !(s.applied&bit))){
            auto n=s;n.applied|=bit;n.localApplied|=bit;n.effects[r]++;
            edges.push_back({n,"commit("+std::to_string(r)+")"});
        }
    }
    if(s.epoch<2){auto n=s;n.epoch++;n.localEpoch=n.epoch;n.localApplied=0;edges.push_back({n,"revoke"});}
    if(s.localEpoch!=0 || s.localApplied!=0){auto n=s;n.localEpoch=0;n.localApplied=0;edges.push_back({n,"restore-old-local"});}
    if(s.localEpoch!=s.epoch){auto n=s;n.localEpoch=s.epoch;edges.push_back({n,"recover-from-anchor"});}
    return edges;
}
int main(int argc,char**argv) {
    const bool broken=argc>1 && std::string(argv[1])=="broken";
    const State init{};
    struct Node {State state;int parent;std::string action;};
    std::vector<Node> nodes{{init,-1,"init"}};
    std::map<State,int> visited{{init,0}};
    for(std::size_t i=0;i<nodes.size();++i){
        const State current=nodes[i].state;
        if(current.effects[0]>1 || current.effects[1]>1){
            std::vector<std::string> trace;
            for(int p=static_cast<int>(i);p>=0;p=nodes[p].parent)
                trace.push_back(nodes[p].action);
            std::cout<<"VIOLATION: request effect applied more than once. Shortest trace:\n";
            for(auto it=trace.rbegin();it!=trace.rend();++it)std::cout<<"  "<<*it<<"\n";
            std::cout<<"distinct states visited="<<visited.size()<<"\n";
            return 2;
        }
        for(auto&& edge:transitions(current,broken)){
            if(!visited.count(edge.next)){
                auto id=static_cast<int>(nodes.size());
                visited[edge.next]=id;
                nodes.push_back({edge.next,static_cast<int>(i),std::move(edge.action)});
            }
        }
    }
    std::cout << "PASS: no duplicate effects in " << visited.size()
              << " reachable states, 2 requests, max epoch 2, model="
              << (broken?"broken":"anchored") << "\n";
}
