#include <iostream>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <ctime>
#include <cstdlib>
#include <random>
#include <algorithm>
#include <any>
#include <numeric>
#include <tuple>
#include <string>

using namespace std;

struct QuestionConfig {
    double weight;
    string match_type; // "similarity", "complementary", "dealbreaker"
};  

struct User {
    vector<double> answers; // 100 answers normalized between 0-1
    unordered_map<string, std::any> preferences; // location, age, etc.
};

class DatingMatchmaker {
private:
    unordered_map<int, QuestionConfig> questions_config;
    unordered_map<int, User> users;

    unordered_map<int, QuestionConfig> default_question_config() {
        unordered_map<int, QuestionConfig> config;
        for (int i = 0; i < 20; i++)
            config[i] = {5.0, "similarity"};
        for (int i = 20; i < 40; i++)
            config[i] = {3.0, "similarity"};
        for (int i = 40; i < 60; i++)
            config[i] = {2.5, "similarity"};
        for (int i = 60; i < 70; i++)
            config[i] = {2.0, "complementary"};
        for (int i = 70; i < 90; i++)
            config[i] = {1.5, "similarity"};
        for (int i = 90; i < 100; i++)
            config[i] = {10.0, "dealbreaker"};
        return config;
    }

    double cosine_similarity(const vector<double>& a, const vector<double>& b, const vector<double>& weights) {
        double dot = 0.0, normA = 0.0, normB = 0.0;
        for (size_t i = 0; i < a.size(); i++) {
            double w = weights.empty() ? 1.0 : weights[i];
            dot += w * a[i] * b[i];
            normA += w * a[i] * a[i];
            normB += w * b[i] * b[i];
        }
        if (normA == 0 || normB == 0) return 0;
        return dot / (sqrt(normA) * sqrt(normB));
    }

    vector<int> check_dealbreakers(const User& u1, const User& u2) {
        vector<int> dealbreakers;
        for (auto& [idx, cfg] : questions_config) {
            if (cfg.match_type == "dealbreaker") {
                double diff = fabs(u1.answers[idx] - u2.answers[idx]);
                if (diff > 0.7) dealbreakers.push_back(idx);
            }
        }
        return dealbreakers;
    }

    double calculate_similarity(const User& u1, const User& u2) {
        vector<int> indices;
        vector<double> w;
        for (auto& [idx, cfg] : questions_config) {
            if (cfg.match_type == "similarity") {
                indices.push_back(idx);
                w.push_back(cfg.weight);
            }
        }
        if (indices.empty()) return 1.0;

        vector<double> a, b;
        for (int idx : indices) {
            a.push_back(u1.answers[idx]);
            b.push_back(u2.answers[idx]);
        }

        // normalize weights
        double sumw = accumulate(w.begin(), w.end(), 0.0);
        for (double &wi : w) wi /= sumw;

        return cosine_similarity(a, b, w);
    }

    double calculate_complementarity(const User& u1, const User& u2) {
        vector<int> indices;
        vector<double> w;
        for (auto& [idx, cfg] : questions_config) {
            if (cfg.match_type == "complementary") {
                indices.push_back(idx);
                w.push_back(cfg.weight);
            }
        }
        if (indices.empty()) return 1.0;

        vector<double> scores;
        for (int idx : indices) {
            double diff = fabs(u1.answers[idx] - u2.answers[idx]);
            double s = 1.0 - fabs(diff - 0.5) * 2.0;
            scores.push_back(s);
        }

        // normalize weights
        double sumw = accumulate(w.begin(), w.end(), 0.0);
        for (double &wi : w) wi /= sumw;

        double weighted = 0;
        for (size_t i = 0; i < scores.size(); i++)
            weighted += scores[i] * w[i];

        return weighted;
    }

public:
    DatingMatchmaker() {
        questions_config = default_question_config();
    }

    void add_user(int user_id, const vector<double>& answers) {
        if (answers.size() != 100)
            throw invalid_argument("Expected 100 answers");
        User u;
        u.answers = answers;
        users[user_id] = u;
    }

    pair<int, unordered_map<string, int>> calculate_compatibility(int u1_id, int u2_id) {
        if (!users.count(u1_id) || !users.count(u2_id))
            throw invalid_argument("User not found");

        User& u1 = users[u1_id];
        User& u2 = users[u2_id];

        // check dealbreakers
        auto db = check_dealbreakers(u1, u2);
        if (!db.empty()) {
            return {0, {{"matched", 0}}};
        }

        double sim = calculate_similarity(u1, u2);
        double comp = calculate_complementarity(u1, u2);

        double total_weight = 0, sim_weight = 0, comp_weight = 0;
        for (auto& [i, cfg] : questions_config) {
            total_weight += cfg.weight;
            if (cfg.match_type == "similarity") sim_weight += cfg.weight;
            if (cfg.match_type == "complementary") comp_weight += cfg.weight;
        }

        double total_score = (sim_weight * sim + comp_weight * comp) / total_weight;
        int percentage = round(total_score * 100);

        unordered_map<string, int> breakdown;
        breakdown["matched"] = 1;
        breakdown["overall_score"] = percentage;
        breakdown["similarity_score"] = round(sim * 100);
        breakdown["complementary_score"] = round(comp * 100);

        return {percentage, breakdown};
    }

    vector<tuple<int,int,unordered_map<string,int>>> find_matches(int user_id, int top_n=10) {
        if (!users.count(user_id))
            throw invalid_argument("User not found");

        vector<tuple<int,int,unordered_map<string,int>>> matches;

        for (auto& [other_id, _] : users) {
            if (other_id == user_id) continue;
            auto [score, breakdown] = calculate_compatibility(user_id, other_id);
            if (score > 0)
                matches.push_back({other_id, score, breakdown});
        }

        sort(matches.begin(), matches.end(),
             [](auto &a, auto &b){ return get<1>(a) > get<1>(b); });

        if ((int)matches.size() > top_n) matches.resize(top_n);
        return matches;
    }
};

int main() {
    srand(time(0));
    DatingMatchmaker matchmaker;

    // Add 5 random users
    for (int uid = 1; uid <= 5; uid++) {
        vector<double> answers(100);
        for (int i = 0; i < 100; i++) {
            answers[i] = (double)rand() / RAND_MAX;
        }
        matchmaker.add_user(uid, answers);
    }

    // Find matches for user 1
    auto matches = matchmaker.find_matches(1);
    cout << "Top matches for User 1:\n";
    for (auto &m : matches) {
        cout << "User " << get<0>(m) << ": " << get<1>(m) << "% compatible\n";
    }
}
