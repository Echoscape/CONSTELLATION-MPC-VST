// Prints every parameter (index, name, range, choices) as JSON, for skin/build_skins.py:  dump_params > build/params.json
#include "../src/Constellation.cpp"
int main()
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/v12drive/x", 1);
    Constellation c;
    std::printf ("{\"params\":[\n");
    for (int i = 0; i < c.numParams(); ++i)
    {
        const auto& p = c.param (i);
        std::printf ("%s{\"index\":%d,\"name\":\"%s\",\"min\":%d,\"max\":%d,\"choices\":[", i ? "," : "", i, p.name.c_str(), (int) p.min, (int) p.max);
        for (size_t k = 0; k < p.choices.size(); ++k) std::printf ("%s\"%s\"", k ? "," : "", p.choices[k].c_str());
        std::printf ("]}\n");
    }
    std::printf ("]}\n"); std::fflush (stdout); _exit (0);
}
