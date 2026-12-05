#include <iostream>
#include <fstream>
#include <sstream>
#include "lookup.h"

// one "key<TAB>value" line per entry
static void save(const BPlusTree &t, const std::string &path)
{
    std::ofstream out(path);
    t.forEach([&](const Key_t &k, const Value_t &v)
              { out << k << '\t' << v << '\n'; });
}

// loading is just re-inserting every saved entry
static void load(BPlusTree &t, const std::string &path)
{
    std::ifstream in(path); // a missing file just means an empty database
    std::string line;
    while (std::getline(in, line))
    {
        size_t tab = line.find('\t');
        if (tab == std::string::npos)
            continue;
        try
        {
            t.insert(std::stoi(line.substr(0, tab)), line.substr(tab + 1));
        }
        catch (const std::exception &)
        {
            continue; // skip a bad line instead of crashing on startup
        }
    }
}
static void printHelp()
{
    std::cout << "commands:\n"
                 "  put <key> <value>   insert or update (value may contain spaces)\n"
                 "  get <key>           print the value for a key\n"
                 "  del <key>           delete a key\n"
                 "  range <lo> <hi>     print all entries with lo <= key <= hi\n"
                 "  count               number of entries\n"
                 "  dump                show leaf contents (for debugging)\n"
                 "  save                write the database to disk\n"
                 "  help                show this message\n"
                 "  quit                save and exit\n";
}

int main()
{
    const std::string file = "data.db";
    BPlusTree t(4);
    load(t, file);

    std::string line;
    printHelp();
    while (std::cout << "> " && std::getline(std::cin, line))
    {
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;

        if (cmd == "put")
        {
            Key_t k;
            Value_t v;
            if (in >> k && std::getline(in >> std::ws, v))
                t[k] = v;
            else
                std::cout << "usage: put <key> <value>\n";
        }
        else if (cmd == "get")
        {
            Key_t k;
            if (!(in >> k))
                std::cout << "usage: get <key>\n";
            else if (Value_t *v = t.find(k))
                std::cout << *v << '\n';
            else
                std::cout << "(not found)\n";
        }
        else if (cmd == "del")
        {
            Key_t k;
            if (in >> k)
                std::cout << (t.erase(k) ? "deleted\n" : "(not found)\n");
            else
                std::cout << "usage: del <key>\n";
        }
        else if (cmd == "range")
        {
            Key_t a, b;
            if (in >> a >> b)
                t.scan(a, b, [](const Key_t &k, const Value_t &v)
                       { std::cout << k << " = " << v << '\n'; });
            else
                std::cout << "usage: range <lo> <hi>\n";
        }
        else if (cmd == "count")
            std::cout << t.size() << '\n';
        else if (cmd == "dump")
            t.printLeaves();
        else if (cmd == "save")
        {
            save(t, file);
            std::cout << "saved\n";
        }
        else if (cmd == "quit")
            break;
        else if (cmd == "help")
            printHelp();
        else if (!cmd.empty())
            std::cout << "unknown command\n";
    }

    save(t, file); // auto-save on exit
}
