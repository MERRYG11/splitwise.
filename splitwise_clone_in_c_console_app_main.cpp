/*
  Splitwise Clone — C++17 Console Application
  -------------------------------------------------
  Features
  - Add users
  - Add expenses with split types: EQUAL, EXACT, PERCENT
  - Auto-compute running balances for each user
  - Show balances (who owes whom)
  - Show per-user balance
  - List expenses
  - Simplify debts using a greedy min-cash-flow algorithm to minimize number of transactions

  Build (any C++17 compiler):
    g++ -std=gnu++17 -O2 -pipe -static -s -o splitwise main.cpp
    # If -static fails on your system, drop it:
    g++ -std=c++17 -O2 -o splitwise main.cpp

  Run:
    ./splitwise

  Sample quick start:
    1) Add users: U1 Alice, U2 Bob, U3 Carol
    2) Add expense (payer Alice) Rs 900 among all three EQUAL
    3) Show balances → Bob owes Alice 300, Carol owes Alice 300
    4) Simplify debts → same as above (already minimal)

  Notes
  - Amounts are stored as double; output is rounded to 2 decimals.
  - IDs are free-form strings, recommended like U1, U2, ...
  - EXACT splits must sum to total amount (±1e-6 tolerance)
  - PERCENT splits must sum to 100 (±1e-6 tolerance)
*/

#include <bits/stdc++.h>
using namespace std;

static constexpr double EPS = 1e-6;

struct User {
    string id;
    string name;
};

enum class SplitType { EQUAL = 1, EXACT = 2, PERCENT = 3 };

string splitTypeToStr(SplitType t){
    switch(t){
        case SplitType::EQUAL: return "EQUAL";
        case SplitType::EXACT: return "EXACT";
        case SplitType::PERCENT: return "PERCENT";
    }
    return "UNKNOWN";
}

struct Expense {
    string id;                // auto or user-provided
    string description;       // optional
    string payerId;           // who paid upfront
    vector<string> participants; // who are sharing
    double amount = 0.0;      // total amount paid
    SplitType splitType = SplitType::EQUAL;
    vector<double> splits;    // for EXACT: amounts; for PERCENT: percents; for EQUAL: empty/ignored
    time_t ts = time(nullptr);
};

class Splitwise {
private:
    unordered_map<string, User> users;               // id -> user
    vector<Expense> expenses;                        // all expenses
    unordered_map<string, double> net;               // id -> net balance (positive means others owe them)

    static double round2(double x){ return round((x + 0.0000001)*100.0)/100.0; }

    void ensureUserExists(const string& id) const{
        if(!users.count(id)) throw runtime_error("User ID not found: " + id);
    }

public:
    void addUser(const string& id, const string& name){
        if(users.count(id)) throw runtime_error("User ID already exists: " + id);
        users[id] = User{id, name};
        if(!net.count(id)) net[id] = 0.0;
    }

    const unordered_map<string, User>& getUsers() const { return users; }

    // Add an expense and update net balances
    // For EQUAL: splits ignored; share = amount / participants.size()
    // For EXACT: splits are exact amounts per participant
    // For PERCENT: splits are percentages per participant (sum to 100)
    void addExpense(const string& id,
                    const string& description,
                    const string& payerId,
                    const vector<string>& participants,
                    double amount,
                    SplitType type,
                    const vector<double>& splits){
        if(amount <= 0) throw runtime_error("Amount must be positive");
        if(participants.empty()) throw runtime_error("At least one participant required");
        ensureUserExists(payerId);
        for(const auto& p: participants) ensureUserExists(p);

        if(type == SplitType::EXACT){
            if(splits.size() != participants.size()) throw runtime_error("EXACT splits count must equal participants count");
            double s = 0.0; for(double v: splits) s += v; 
            if(fabs(s-amount) > 1e-4) throw runtime_error("EXACT splits must sum to total amount");
        } else if(type == SplitType::PERCENT){
            if(splits.size() != participants.size()) throw runtime_error("PERCENT splits count must equal participants count");
            double s = 0.0; for(double v: splits) s += v; 
            if(fabs(s-100.0) > 1e-4) throw runtime_error("PERCENT splits must sum to 100");
        }

        Expense e;
        e.id = id.empty() ? ("E" + to_string(expenses.size()+1)) : id;
        e.description = description;
        e.payerId = payerId;
        e.participants = participants;
        e.amount = amount;
        e.splitType = type;
        e.splits = splits;
        e.ts = time(nullptr);
        expenses.push_back(e);

        // Update net balances
        // Payer's net increases by total amount; each participant's share decreases.
        net[payerId] += amount;

        if(type == SplitType::EQUAL){
            double share = amount / participants.size();
            for(const auto& pid : participants){
                net[pid] -= share;
            }
        } else if(type == SplitType::EXACT){
            for(size_t i=0;i<participants.size();++i){
                net[participants[i]] -= splits[i];
            }
        } else { // PERCENT
            for(size_t i=0;i<participants.size();++i){
                double share = amount * (splits[i]/100.0);
                net[participants[i]] -= share;
            }
        }
    }

    // Show all pairwise balances (who owes whom), derived from net[]
    // We do not mutate net[] here; just compute a settlement preview.
    vector<tuple<string,string,double>> computeSettlements() const {
        // Create creditors (net>0) and debtors (net<0)
        struct Node{ string id; double amt; }; // amt >= 0
        vector<Node> cred, debt;
        for(const auto& kv : net){
            double v = kv.second;
            if(v > 1e-6) cred.push_back({kv.first, v});
            else if(v < -1e-6) debt.push_back({kv.first, -v}); // store positive amount owed
        }
        // Greedy match
        size_t i=0, j=0;
        vector<tuple<string,string,double>> res; // debtor -> creditor -> amount
        while(i<debt.size() && j<cred.size()){
            double x = min(debt[i].amt, cred[j].amt);
            if(x > 1e-9) res.emplace_back(debt[i].id, cred[j].id, round2(x));
            debt[i].amt -= x;
            cred[j].amt -= x;
            if(debt[i].amt <= 1e-9) ++i;
            if(cred[j].amt <= 1e-9) ++j;
        }
        return res;
    }

    // For display: map user id to string name
    string userLabel(const string& id) const {
        auto it = users.find(id);
        return it==users.end()? id : (it->second.name + " (" + it->second.id + ")");
    }

    void printAllBalances(ostream& os = cout) const {
        os << "\n---- Balances (net): positive => others owe them, negative => they owe others ----\n";
        if(users.empty()) { os << "No users.\n"; return; }
        vector<pair<string,double>> arr(net.begin(), net.end());
        sort(arr.begin(), arr.end(), [](auto&a, auto&b){return a.first < b.first;});
        for(const auto& kv : arr){
            os << setw(12) << userLabel(kv.first) << ": " << fixed << setprecision(2) << round2(kv.second) << '\n';
        }
        os << "-------------------------------------------------------------------------------\n";
    }

    void printUserBalance(const string& uid, ostream& os = cout) const {
        ensureUserExists(uid);
        double v = 0.0;
        auto it = net.find(uid);
        if(it != net.end()) v = it->second;
        os << userLabel(uid) << " net balance: " << fixed << setprecision(2) << round2(v) << "\n";
        os << (v > EPS ? "(others owe them)\n" : (v < -EPS ? "(they owe others)\n" : "(settled)\n"));
    }

    void listExpenses(ostream& os = cout) const {
        if(expenses.empty()) { os << "No expenses yet.\n"; return; }
        os << "\n---- Expenses ----\n";
        for(const auto& e : expenses){
            tm *lt = localtime(&e.ts);
            char buf[64];
            strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", lt);
            os << e.id << " | " << buf << " | payer: " << userLabel(e.payerId)
               << " | total: " << fixed << setprecision(2) << e.amount
               << " | type: " << splitTypeToStr(e.splitType)
               << " | desc: " << e.description << '\n';
            os << "    participants: ";
            for(size_t i=0;i<e.participants.size();++i){
                os << userLabel(e.participants[i]);
                if(i+1<e.participants.size()) os << ", ";
            }
            if(e.splitType==SplitType::EXACT){
                os << "\n    exact splits: ";
                for(size_t i=0;i<e.splits.size();++i){
                    os << fixed << setprecision(2) << e.splits[i];
                    if(i+1<e.splits.size()) os << ", ";
                }
            } else if(e.splitType==SplitType::PERCENT){
                os << "\n    percent splits: ";
                for(size_t i=0;i<e.splits.size();++i){
                    os << fixed << setprecision(2) << e.splits[i] << "%";
                    if(i+1<e.splits.size()) os << ", ";
                }
            }
            os << "\n";
        }
        os << "-------------------\n";
    }
};

// ---------------- CLI Helpers ----------------

int readInt(const string& prompt){
    while(true){
        cout << prompt; 
        string s; if(!getline(cin, s)) throw runtime_error("Input closed");
        stringstream ss(s); int x; if(ss>>x) return x; 
        cout << "Invalid integer. Try again.\n";
    }
}

double readDouble(const string& prompt){
    while(true){
        cout << prompt; 
        string s; if(!getline(cin, s)) throw runtime_error("Input closed");
        stringstream ss(s); double x; if(ss>>x) return x; 
        cout << "Invalid number. Try again.\n";
    }
}

string readLine(const string& prompt){
    cout << prompt; string s; if(!getline(cin, s)) throw runtime_error("Input closed"); return s; }

vector<string> splitCSV(const string& s){
    vector<string> out; string cur; stringstream ss(s);
    while(getline(ss, cur, ',')){
        // trim
        size_t a=cur.find_first_not_of(" \t\n\r");
        size_t b=cur.find_last_not_of(" \t\n\r");
        if(a==string::npos) out.push_back(""); else out.push_back(cur.substr(a,b-a+1));
    }
    return out;
}

SplitType askSplitType(){
    while(true){
        cout << "Split type? (1=EQUAL, 2=EXACT, 3=PERCENT): ";
        string s; getline(cin, s); 
        if(s=="1") return SplitType::EQUAL;
        if(s=="2") return SplitType::EXACT;
        if(s=="3") return SplitType::PERCENT;
        cout << "Invalid choice.\n";
    }
}

int main(){
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    Splitwise app;

    cout << "==============================================\n";
    cout << "          Splitwise Clone (C++ Console)        \n";
    cout << "==============================================\n";

    while(true){
        cout << "\nMenu:\n";
        cout << " 1) Add user\n";
        cout << " 2) Add expense\n";
        cout << " 3) Show all balances\n";
        cout << " 4) Show user balance\n";
        cout << " 5) List expenses\n";
        cout << " 6) Simplify & show suggested transactions\n";
        cout << " 0) Exit\n";

        int choice = readInt("Choose: ");
        try{
            if(choice==0){
                cout << "Goodbye!\n"; break;
            }
            else if(choice==1){
                string id = readLine("Enter user ID (e.g., U1): ");
                string name = readLine("Enter name: ");
                app.addUser(id, name);
                cout << "Added user: " << name << " (" << id << ")\n";
            }
            else if(choice==2){
                string eid = readLine("Expense ID (optional, leave blank for auto): ");
                string desc = readLine("Description: ");
                string payer = readLine("Payer ID: ");
                string parts = readLine("Participants (comma-separated user IDs): ");
                vector<string> participants = splitCSV(parts);
                double amt = readDouble("Total amount: ");
                SplitType t = askSplitType();
                vector<double> splits;
                if(t == SplitType::EXACT){
                    cout << "Enter EXACT amounts for each participant, comma-separated (same order): ";
                    string sv; getline(cin, sv);
                    string cur; stringstream ss(sv);
                    while(getline(ss, cur, ',')){
                        stringstream s2(cur); double v; if(!(s2>>v)) v = 0.0; splits.push_back(v);
                    }
                } else if(t == SplitType::PERCENT){
                    cout << "Enter PERCENT splits for each participant, comma-separated (same order, must sum to 100): ";
                    string sv; getline(cin, sv);
                    string cur; stringstream ss(sv);
                    while(getline(ss, cur, ',')){
                        stringstream s2(cur); double v; if(!(s2>>v)) v = 0.0; splits.push_back(v);
                    }
                }
                app.addExpense(eid, desc, payer, participants, amt, t, splits);
                cout << "Expense added.\n";
            }
            else if(choice==3){
                app.printAllBalances(cout);
            }
            else if(choice==4){
                string uid = readLine("User ID: ");
                app.printUserBalance(uid, cout);
            }
            else if(choice==5){
                app.listExpenses(cout);
            }
            else if(choice==6){
                auto settlements = app.computeSettlements();
                if(settlements.empty()){
                    cout << "All settled! Nothing owed.\n";
                } else {
                    cout << "\nSuggested transactions to settle: \n";
                    for(auto &t : settlements){
                        string from = get<0>(t);
                        string to   = get<1>(t);
                        double amt  = get<2>(t);
                        cout << "  " << from << " -> " << to << ": " << fixed << setprecision(2) << amt << "\n";
                    }
                }
            }
            else{
                cout << "Unknown choice. Try again.\n";
            }
        } catch(const exception& e){
            cerr << "Error: " << e.what() << "\n";
        }
    }

    return 0;
}
