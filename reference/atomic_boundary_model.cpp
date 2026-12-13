// Independent explicit-state exploration of the atomicity boundary for ONE operation.
// This model intentionally does not include or call the SQLite implementation.
// Modes: atomic (expected safe), external-first (expected duplicate),
// external-last (expected lost effect after crash), replicas (expected double effect).
#include <iostream>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

struct State {
    int phase=0;   // 0 idle, 1 begun, 2 staged/external, 3 ready to commit
    int receipt=0; // durable receipt, 0 or 1
    int effect=0;  // effect count on resource or separate external target
    int crashes=0; // cap crash loop to keep the state space finite
    bool lost=false;
    auto key()const{return std::tie(phase,receipt,effect,crashes,lost);}
    bool operator<(const State& x)const{return key()<x.key();}
};
struct Edge {State next;std::string action;};
static std::vector<Edge> moves(const State& s,const std::string& mode){
    std::vector<Edge> out;
    auto add=[&](State n,std::string action){out.push_back({n,std::move(action)});};
    if(mode=="replicas"){
        // Store A and B each enforce uniqueness locally. Here receipt is a bitmask.
        if(!(s.receipt&1)){auto n=s;n.receipt|=1;n.effect++;add(n,"replica-A commits request");}
        if(!(s.receipt&2)){auto n=s;n.receipt|=2;n.effect++;add(n,"replica-B commits same request");}
        return out;
    }
    if(s.phase==0 && !s.receipt){auto n=s;n.phase=1;add(n,"begin request");}
    if(s.phase>0 && s.crashes<2){
        auto n=s;n.phase=0;n.crashes++;
        if(mode=="external-last" && s.phase==2 && s.receipt && !s.effect)n.lost=true;
        add(n,"process crash before external completion");
    }
    if(mode=="atomic"){
        if(s.phase==1){auto n=s;n.phase=2;add(n,"stage receipt inside transaction");}
        if(s.phase==2){auto n=s;n.phase=3;add(n,"stage effect inside same transaction");}
        if(s.phase==3){auto n=s;n.phase=0;n.receipt=1;n.effect=1;add(n,"single atomic commit");}
    }else if(mode=="external-first"){
        if(s.phase==1){auto n=s;n.phase=2;n.effect++;add(n,"external effect (not transactional)");}
        if(s.phase==2){auto n=s;n.phase=3;add(n,"stage receipt (uncommitted)");}
        if(s.phase==3){auto n=s;n.phase=0;n.receipt=1;add(n,"commit receipt");}
    }else if(mode=="external-last"){
        if(s.phase==1){auto n=s;n.phase=2;n.receipt=1;add(n,"commit receipt first");}
        if(s.phase==2){auto n=s;n.phase=0;n.effect++;add(n,"external effect later");}
    }
    return out;
}
int main(int argc,char** argv){
    std::string mode=argc>1?argv[1]:"atomic";
    if(mode!="atomic" && mode!="external-first" && mode!="external-last" && mode!="replicas"){
        std::cerr<<"expected atomic|external-first|external-last|replicas\n";return 4;
    }
    struct Node {State state;int parent;std::string action;};
    std::vector<Node> nodes{{State{},-1,"init"}};
    std::map<State,int> seen{{State{},0}};
    for(size_t i=0;i<nodes.size();++i){
        auto s=nodes[i].state;
        bool unsafe=s.effect>1 || (mode=="external-last" && s.lost);
        if(unsafe){
            std::vector<std::string> trace;
            for(int p=static_cast<int>(i);p>=0;p=nodes[p].parent)trace.push_back(nodes[p].action);
            std::cout<<"COUNTEREXAMPLE: mode="<<mode<<" effect="<<s.effect<<" receipt="<<s.receipt<<"\n";
            for(auto it=trace.rbegin();it!=trace.rend();++it)std::cout<<"  "<<*it<<"\n";
            std::cout<<"states="<<seen.size()<<"\n";return 2;
        }
        if(mode=="atomic" && s.receipt!=s.effect){std::cerr<<"internal invariant violation\n";return 3;}
        for(auto& edge:moves(s,mode))if(!seen.count(edge.next)){
            int new_id=static_cast<int>(nodes.size());seen[edge.next]=new_id;
            nodes.push_back({std::move(edge.next),static_cast<int>(i),std::move(edge.action)});
        }
    }
    std::cout<<"PASS mode="<<mode<<" states="<<seen.size()<<" no violation under declared transitions\n";
    return 0;
}
