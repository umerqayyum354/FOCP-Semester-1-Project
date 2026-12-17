
#include <bankchain.h>

string computeMerkleRoot(const Block& b) {
    if (b.txCount <= 0) {
        return generateSeal("EMPTY", teamSeed);
    }
    string level[maxBlockTx + 1];
    int count = b.txCount;
    for (int i = 0; i < count; i++) {
        level[i] = txHash(b.txs[i]);
    }
    while (count > 1) {
        if (count % 2 == 1) {
            level[count] = level[count - 1];   // duplicate last hash for odd count
            count++;
        }
        int newCount = 0;
        for (int i = 0; i < count; i += 2) {
            level[newCount] = generateSeal(level[i] + level[i + 1], teamSeed);
            newCount++;
        }
        count = newCount;
    }
    return level[0];
}

string blockHash(const Block& b) {
    string text = to_string(b.blockIndex) + "|" + to_string(b.timestamp) + "|" + b.previousHash + "|" +
        b.merkleRoot + "|" + to_string(b.nonce) + "|" + to_string(b.difficulty) + "|" +
        to_string(b.txCount) + "|" + b.data;
    return generateSeal(text, teamSeed);
}

bool meetsDifficulty(const string& hash, int difficulty) {
    if ((int)hash.length() < difficulty) return false;
    for (int i = 0; i < difficulty; i++) {
        if (hash[i] != '0') return false;
    }
    return true;
}

static bool failAt(int blockIndex, string reason) {
    cout << "\n*** VERIFICATION FAILED ***" << endl;
    if (blockIndex >= 0) {
        cout << "  Block  : " << blockIndex << endl;
    }
    else {
        cout << "  Block  : (not inside a block)" << endl;
    }
    cout << "  Reason : " << reason << endl;
    return false;
}

static bool verifyInside(int* seenIds) {
    int seenCount = 0;

    // Validate wallet starting balance, address/key match, and security fields
    for (int i = 0; i < userCount; i++) {
        if (users[i].startBalance != startBalanceDefault) {
            return failAt(-1, "wallet '" + users[i].username + "' start_balance was altered (" +
                to_string(users[i].startBalance) + " != " + to_string(startBalanceDefault) + ")");
        }
        if (makeAddress(users[i].n, users[i].e) != users[i].address) {
            return failAt(-1, "wallet '" + users[i].username + "' public key does not match its address");
        }
        if (users[i].pinSeal.length() != 16 || !isAllDigits(users[i].pinSeal)) {
            return failAt(-1, "wallet '" + users[i].username + "' has an invalid pin_hash format");
        }
        if (users[i].failedPins < 0 || users[i].failedPins > maxPinTries) {
            return failAt(-1, "wallet '" + users[i].username + "' has an out-of-range failed_pins value");
        }
        if (users[i].blocked != 0 && users[i].blocked != 1) {
            return failAt(-1, "wallet '" + users[i].username + "' has an invalid blocked flag");
        }
    }

    UserAccount temp[maxUsers];
    for (int i = 0; i < userCount; i++) {
        temp[i] = users[i];
        temp[i].balance = users[i].startBalance;
        temp[i].lastWithdraw = -1000;
        temp[i].dailyDay = -1;
        temp[i].dailySpent = 0;
    }

    if (chain.genesis == nullptr) {
        return failAt(-1, "the chain has no genesis block");
    }

    Block* cur = chain.genesis;
    Block* prev = nullptr;
    int position = 0;

    while (cur != nullptr) {
        // (a) recompute hash
        string again = blockHash(*cur);
        if (again != cur->hash) {
            return failAt(position, "stored hash " + cur->hash + " differs from recomputed hash " + again +
                " (block contents were changed)");
        }

        // (b) previous-hash link
        if (prev == nullptr) {
            if (cur->previousHash != "0") {
                return failAt(position, "genesis block must have previous hash 0");
            }
        }
        else if (cur->previousHash != prev->hash) {
            return failAt(position, "previous-hash link broken: block stores " + cur->previousHash +
                " but block " + to_string(position - 1) + " has hash " + prev->hash);
        }

        // (c) proof-of-work
        if (prev != nullptr) {
            if (cur->difficulty != defaultDifficulty) {
                return failAt(position, "block difficulty is " + to_string(cur->difficulty) +
                    " but chain difficulty is " + to_string(defaultDifficulty));
            }
            if (!meetsDifficulty(cur->hash, cur->difficulty)) {
                return failAt(position, "proof-of-work condition not satisfied");
            }
        }

        // (d) Merkle root
        if (cur->txCount < 0 || cur->txCount > maxBlockTx || (prev == nullptr && cur->txCount != 0) ||
            (prev != nullptr && cur->txCount < 1)) {
            return failAt(position, "invalid transaction count " + to_string(cur->txCount));
        }
        string root = computeMerkleRoot(*cur);
        if (root != cur->merkleRoot) {
            return failAt(position, "Merkle root does not match the transactions");
        }

        if (prev != nullptr) {
            // (e) signatures, coinbase, and confirmed status
            Transaction& cb = cur->txs[0];
            if (cb.sender != "SYSTEM" || cb.signature != "COINBASE") {
                return failAt(position, "first transaction must be the coinbase from SYSTEM");
            }
            if (cb.status != statusConfirmed) {
                return failAt(position, "coinbase transaction status is not confirmed");
            }
            for (int j = 1; j < cur->txCount; j++) {
                Transaction& t = cur->txs[j];
                if (t.status != statusConfirmed) {
                    return failAt(position, "transaction " + to_string(t.id) + " status in block is not confirmed");
                }
                int s = findUserByAddress(t.sender);
                int r = findUserByAddress(t.receiver);
                if (s < 0) return failAt(position, "transaction " + to_string(t.id) + ": sender wallet does not exist");
                if (r < 0) return failAt(position, "transaction " + to_string(t.id) + ": receiver wallet does not exist");
                if (!verifySignature(t, users[s])) {
                    return failAt(position, "transaction " + to_string(t.id) + ": invalid digital signature");
                }
            }

            // (f) double-spend, balances and smart rules
            long long feeSum = 0;
            for (int j = 0; j < cur->txCount; j++) {
                Transaction& t = cur->txs[j];
                for (int k = 0; k < seenCount; k++) {
                    if (seenIds[k] == t.id) {
                        return failAt(position, "transaction id " + to_string(t.id) + " appears twice (double-spend)");
                    }
                }
                seenIds[seenCount++] = t.id;
            }
            for (int j = 1; j < cur->txCount; j++) {
                Transaction& t = cur->txs[j];
                int s = findUserByAddress(t.sender);
                int r = findUserByAddress(t.receiver);
                if (s == r) return failAt(position, "transaction " + to_string(t.id) + ": self-transfer");
                if (t.amount <= 0 || t.fee < 0) {
                    return failAt(position, "transaction " + to_string(t.id) + ": invalid amount or fee");
                }
                string why;
                if (ruleEngine(temp[s], t, position, why) != ruleOk) {
                    return failAt(position, "transaction " + to_string(t.id) + " breaks a rule: " + why);
                }
                applyTransaction(temp[s], temp[r], t, position);
                if (temp[s].balance < 0) {
                    return failAt(position, "transaction " + to_string(t.id) + " makes a balance negative");
                }
                feeSum += t.fee;
            }
            if (cb.amount != chain.reward + feeSum) {
                return failAt(position, "coinbase amount mismatch");
            }
            int m = findUserByAddress(cb.receiver);
            if (m < 0) return failAt(position, "coinbase receiver wallet does not exist");
            temp[m].balance += cb.amount;
        }

        prev = cur;
        cur = cur->next;
        position++;
    }

    for (int i = 0; i < userCount; i++) {
        if (temp[i].balance != users[i].balance) {
            return failAt(-1, "wallet '" + users[i].username + "' stores balance " + to_string(users[i].balance) +
                " but the chain says " + to_string(temp[i].balance));
        }
    }

    return true;
}

bool verifyChain() {
    int capacity = chain.length * maxBlockTx + 1;
    int* seenIds = new int[capacity];
    bool ok = verifyInside(seenIds);
    delete[] seenIds;
    if (ok) {
        cout << "\nChain is VALID: " << chain.length << " blocks, " << userCount
            << " wallets, all hashes, links, proofs, Merkle roots, signatures and rules are correct." << endl;
    }
    return ok;
}

void tamperDemo() {
    if (chain.length < 2) {
        cout << "Mine at least one block first." << endl;
        return;
    }
    cout << "\nTamper demo - choose the attack:" << endl;
    cout << "  1. Change the amount of a transaction" << endl;
    cout << "  2. Change the timestamp of a block" << endl;
    int attack = readInt("Attack: ", 1, 2);
    int blockNo = readInt("Block number to attack (1 to " + to_string(chain.length - 1) + "): ", 1, chain.length - 1);
    Block* b = getBlock(blockNo);

    if (attack == 1 && b->txCount < 2) {
        cout << "That block has no normal transaction (only the coinbase). Pick another block or attack 2." << endl;
        return;
    }

    long long oldAmount = b->txs[1].amount;
    long long oldTimestamp = b->timestamp;

    if (attack == 1) {
        b->txs[1].amount += 500;
        cout << "Attack: amount of transaction " << b->txs[1].id << " changed from " << oldAmount
            << " to " << b->txs[1].amount << endl;
    }
    else {
        b->timestamp += 1;
        cout << "Attack: timestamp of block " << blockNo << " changed by 1 second" << endl;
    }

    cout << "\nRunning the verifier on the damaged chain..." << endl;
    if (!verifyChain()) {
        cout << "\n>>> TAMPERING DETECTED <<<" << endl;
    }
    else {
        cout << "\n>>> The attack was NOT detected! <<<" << endl;
    }

    b->txs[1].amount = oldAmount;
    b->timestamp = oldTimestamp;
    cout << "\nBlock repaired. Verifying again:" << endl;
    verifyChain();
}
