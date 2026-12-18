#include "bankchain.h"

int ruleEngine(const UserAccount& u, const Transaction& t, int blockIndex, string& reason) {
    int today = blockIndex / dayLengthBlocks;
    long long spentToday = 0;
    if (u.dailyDay == today) {
        spentToday = u.dailySpent;
    }

    if (u.balance < t.amount + t.fee) {
        reason = "insufficient balance";
        return ruleFail;
    }
    // Rule 2: minimum balance
    if (u.balance - t.amount - t.fee < minimumBalance) {
        reason = "minimum balance rule (balance would drop below " + to_string(minimumBalance) + ")";
        return ruleFail;
    }
    // Rule 1: daily withdrawal limit
    if (spentToday + t.amount > u.dailyLimit) {
        reason = "daily withdrawal limit of " + to_string(u.dailyLimit) + " exceeded";
        return ruleFail;
    }
    // Rule 4: cooldown between withdrawals
    if (blockIndex - u.lastWithdraw < cooldownBlocks) {
        reason = "cooldown rule (wait " + to_string(cooldownBlocks) + " blocks between withdrawals)";
        return ruleWait;
    }
    return ruleOk;
}

void applyTransaction(UserAccount& sender, UserAccount& receiver, const Transaction& t, int blockIndex) {
    int today = blockIndex / dayLengthBlocks;
    if (sender.dailyDay != today) {
        sender.dailyDay = today;
        sender.dailySpent = 0;
    }
    sender.balance = sender.balance - t.amount - t.fee;
    receiver.balance = receiver.balance + t.amount;
    sender.dailySpent = sender.dailySpent + t.amount;
    sender.lastWithdraw = blockIndex;
}

void mineBlock(int minerIndex) {
    Block* b = new Block;
    b->blockIndex = chain.length;
    b->timestamp = time(0);
    b->previousHash = chain.latest->hash;
    b->difficulty = chain.difficulty;
    b->nonce = 0;
    b->next = nullptr;
    b->txCount = 1;                          // slot 0 is reserved for coinbase

    sortMempoolByFee();

    Transaction leftover[maxMempool];
    int leftoverCount = 0;
    long long totalFees = 0;

    for (int i = 0; i < mempoolCount; i++) {
        Transaction t = mempool[i];

        if (b->txCount >= maxBlockTx) {
            leftover[leftoverCount] = t;
            leftoverCount++;
            continue;
        }
        int s = findUserByAddress(t.sender);
        int r = findUserByAddress(t.receiver);
        if (s < 0 || r < 0) {
            cout << "  Tx " << t.id << " rejected: wallet not found" << endl;
            recordRejection("Tx " + to_string(t.id) + ": wallet not found");
            continue;
        }

        // Verify digital signature before confirming a pending mempool tx
        if (!verifySignature(t, users[s])) {
            cout << "  Tx " << t.id << " rejected: invalid digital signature (possible mempool tampering)" << endl;
            recordRejection("Tx " + to_string(t.id) + ": invalid digital signature");
            continue;
        }

        string reason;
        int code = ruleEngine(users[s], t, b->blockIndex, reason);
        if (code == ruleOk) {
            applyTransaction(users[s], users[r], t, b->blockIndex);
            t.status = statusConfirmed;
            b->txs[b->txCount] = t;
            b->txCount++;
            totalFees += t.fee;
        }
        else if (code == ruleWait) {
            cout << "  Tx " << t.id << " stays pending: " << reason << endl;
            leftover[leftoverCount] = t;
            leftoverCount++;
        }
        else {
            cout << "  Tx " << t.id << " rejected: " << reason << endl;
            recordRejection("Tx " + to_string(t.id) + ": " + reason);
        }
    }
    for (int i = 0; i < leftoverCount; i++) {
        mempool[i] = leftover[i];
    }
    mempoolCount = leftoverCount;

    // Coinbase transaction: block reward + all fees go to the miner
    Transaction cb;
    cb.id = nextTxId++;
    cb.sender = "SYSTEM";
    cb.receiver = users[minerIndex].address;
    cb.amount = chain.reward + totalFees;
    cb.fee = 0;
    cb.timestamp = b->timestamp;
    cb.signature = "COINBASE";
    cb.status = statusConfirmed;
    b->txs[0] = cb;
    users[minerIndex].balance += cb.amount;

    b->merkleRoot = computeMerkleRoot(*b);

    cout << "Mining block " << b->blockIndex << " (difficulty " << b->difficulty << ")..." << endl;
    clock_t startTime = clock();
    long long attempts = 0;
    while (true) {
        b->hash = blockHash(*b);
        attempts++;
        if (meetsDifficulty(b->hash, b->difficulty)) break;
        b->nonce++;
    }
    double seconds = (double)(clock() - startTime) / CLOCKS_PER_SEC;

    chain.latest->next = b;
    chain.latest = b;
    chain.length++;

    stats.blocksMined++;
    stats.totalTransactions += b->txCount - 1;
    stats.totalAttempts += attempts;
    stats.totalMiningSeconds += seconds;
    stats.totalFees += totalFees;

    cout << "Block " << b->blockIndex << " mined by " << users[minerIndex].username << endl;
    cout << "  Transactions : " << b->txCount - 1 << " (+ coinbase of " << cb.amount << ")" << endl;
    cout << "  Nonce        : " << b->nonce << endl;
    cout << "  Attempts     : " << attempts << endl;
    cout << "  Time taken   : " << seconds << " seconds" << endl;
    cout << "  Block hash   : " << b->hash << endl;
}
