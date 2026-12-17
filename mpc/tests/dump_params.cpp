// Prints every parameter (index, name, number of choices) as JSON, for skin/apply_v12.py.
#include "../src/Constellation.cpp"
int main(){ setenv("MPC_PLUGIN_FOLDER","/tmp/v12drive/x",1); Constellation c; std::printf("{\"params\":[\n");
 for(int i=0;i<c.numParams();++i){ const auto& p=c.param(i); std::printf("%s{\"index\":%d,\"name\":\"%s\",\"steps\":%d}\n", i?",":"", i, p.name.c_str(), (int)p.choices.size()); }
 std::printf("]}\n"); std::fflush(stdout); _exit(0);}
