#include <bits/stdc++.h>
#include <thread>
#include <mutex>
using namespace std;

struct Customer { int id, nationId; };
struct Order { int id, customerId; string orderDate; };
struct LineItem { int orderId, supplierId; double price, discount; };
struct Supplier { int id, nationId; };
struct Nation { int id, regionId; string name; };
struct Region { int id; string name; };

mutex resultLock;

vector<Region> loadRegions(const string& basePath) {
    vector<Region> regions;
    ifstream file(basePath + "/region.tbl");
    string line, token;

    while (getline(file, line)) {
        stringstream ss(line);
        Region r;
        getline(ss, token, '|'); r.id = stoi(token);
        getline(ss, token, '|'); r.name = token;
        regions.push_back(r);
    }
    return regions;
}

vector<Nation> loadNations(const string& basePath) {
    vector<Nation> nations;
    ifstream file(basePath + "/nation.tbl");
    string line, token;

    while (getline(file, line)) {
        stringstream ss(line);
        Nation n;
        getline(ss, token, '|'); n.id = stoi(token);
        getline(ss, token, '|'); n.name = token;
        getline(ss, token, '|'); n.regionId = stoi(token);
        nations.push_back(n);
    }
    return nations;
}

vector<Supplier> loadSuppliers(const string& basePath) {
    vector<Supplier> suppliers;
    ifstream file(basePath + "/supplier.tbl");
    string line, token;

    while (getline(file, line)) {
        stringstream ss(line);
        Supplier s;
        getline(ss, token, '|'); s.id = stoi(token);
        getline(ss, token, '|');
        getline(ss, token, '|');
        getline(ss, token, '|'); s.nationId = stoi(token);
        suppliers.push_back(s);
    }
    return suppliers;
}

vector<Customer> loadCustomers(const string& basePath) {
    vector<Customer> customers;
    ifstream file(basePath + "/customer.tbl");
    string line, token;

    while (getline(file, line)) {
        stringstream ss(line);
        Customer c;
        getline(ss, token, '|'); c.id = stoi(token);
        getline(ss, token, '|');
        getline(ss, token, '|');
        getline(ss, token, '|'); c.nationId = stoi(token);
        customers.push_back(c);
    }
    return customers;
}

vector<Order> loadOrders(const string& basePath) {
    vector<Order> orders;
    ifstream file(basePath + "/orders.tbl");
    string line, token;

    while (getline(file, line)) {
        stringstream ss(line);
        Order o;
        getline(ss, token, '|'); o.id = stoi(token);
        getline(ss, token, '|'); o.customerId = stoi(token);
        getline(ss, token, '|');
        getline(ss, token, '|');
        getline(ss, token, '|'); o.orderDate = token;
        orders.push_back(o);
    }
    return orders;
}

vector<LineItem> loadLineItems(const string& basePath) {
    vector<LineItem> items;
    ifstream file(basePath + "/lineitem.tbl");
    string line, token;

    while (getline(file, line)) {
        stringstream ss(line);
        LineItem li;
        getline(ss, token, '|'); li.orderId = stoi(token);
        getline(ss, token, '|');
        getline(ss, token, '|'); li.supplierId = stoi(token);
        getline(ss, token, '|');
        getline(ss, token, '|');
        getline(ss, token, '|'); li.price = stod(token);
        getline(ss, token, '|'); li.discount = stod(token);
        items.push_back(li);
    }
    return items;
}

void processPartition(
    vector<LineItem>& items,
    int startIdx,
    int endIdx,
    unordered_map<int,int>& orderToCustomer,
    unordered_map<int,int>& customerToNation,
    unordered_map<int,int>& supplierToNation,
    unordered_map<int,string>& nationNames,
    unordered_map<string,double>& finalResult
) {
    unordered_map<string,double> localAgg;

    for (int i = startIdx; i < endIdx; i++) {
        auto &li = items[i];

        if (!orderToCustomer.count(li.orderId)) continue;

        int customerId = orderToCustomer[li.orderId];
        if (!customerToNation.count(customerId)) continue;
        if (!supplierToNation.count(li.supplierId)) continue;

        if (customerToNation[customerId] != supplierToNation[li.supplierId]) continue;

        string nation = nationNames[supplierToNation[li.supplierId]];
        double revenue = li.price * (1 - li.discount);

        localAgg[nation] += revenue;
    }

    lock_guard<mutex> guard(resultLock);
    for (auto &entry : localAgg) {
        finalResult[entry.first] += entry.second;
    }
}

int main(int argc, char* argv[]) {

    string dataPath, outputPath;
    int threadCount = 1;

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--table_path") dataPath = argv[++i];
        else if (arg == "--result_path") outputPath = argv[++i];
        else if (arg == "--threads") threadCount = stoi(argv[++i]);
    }

    auto start = chrono::high_resolution_clock::now();

    auto regions = loadRegions(dataPath);
    auto nations = loadNations(dataPath);
    auto suppliers = loadSuppliers(dataPath);
    auto customers = loadCustomers(dataPath);
    auto orders = loadOrders(dataPath);
    auto lineItems = loadLineItems(dataPath);

    unordered_set<int> asiaRegions;
    for (auto &r : regions)
        if (r.name == "ASIA")
            asiaRegions.insert(r.id);

    unordered_map<int,string> nationMap;
    for (auto &n : nations)
        if (asiaRegions.count(n.regionId))
            nationMap[n.id] = n.name;

    unordered_map<int,int> supplierMap;
    for (auto &s : suppliers)
        if (nationMap.count(s.nationId))
            supplierMap[s.id] = s.nationId;

    unordered_map<int,int> customerMap;
    for (auto &c : customers)
        if (nationMap.count(c.nationId))
            customerMap[c.id] = c.nationId;

    unordered_map<int,int> orderMap;
    for (auto &o : orders)
        if (o.orderDate >= "1994-01-01" && o.orderDate < "1995-01-01")
            orderMap[o.id] = o.customerId;

    unordered_map<string,double> revenueByNation;

    vector<thread> workers;
    int total = lineItems.size();
    int chunkSize = total / threadCount;

    for (int i = 0; i < threadCount; i++) {
        int startIdx = i * chunkSize;
        int endIdx = (i == threadCount - 1) ? total : startIdx + chunkSize;

        workers.emplace_back(
            processPartition,
            ref(lineItems),
            startIdx,
            endIdx,
            ref(orderMap),
            ref(customerMap),
            ref(supplierMap),
            ref(nationMap),
            ref(revenueByNation)
        );
    }

    for (auto &t : workers) t.join();

    vector<pair<string,double>> sortedResult(revenueByNation.begin(), revenueByNation.end());
    sort(sortedResult.begin(), sortedResult.end(),
         [](auto &a, auto &b) { return a.second > b.second; });

    ofstream outFile(outputPath + "/result.txt");

    cout << fixed << setprecision(2);
    outFile << fixed << setprecision(2);

    for (auto &entry : sortedResult) {
        cout << entry.first << " " << entry.second << "\n";
        outFile << entry.first << " " << entry.second << "\n";
    }

    auto end = chrono::high_resolution_clock::now();
    double runtime = chrono::duration<double>(end - start).count();

    cout << "Runtime: " << runtime << " sec\n";
    outFile << "Runtime: " << runtime << " sec\n";

    return 0;
}