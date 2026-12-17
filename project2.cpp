#include "bankchain.h"

void initChain() {
    Block* g = new Block;
    g->blockIndex = 0;
    g->timestamp = genesisTimestamp;
    g->previousHash = "0";
    g->data = genesisData;
    g->nonce = 0;
    g->difficulty = 0;
    g->txCount = 0;
    g->merkleRoot = computeMerkleRoot(*g);
    g->hash = blockHash(*g);
    g->next = nullptr;

    chain.genesis = g;
    chain.latest = g;
    chain.length = 1;
    chain.difficulty = defaultDifficulty;
    chain.reward = miningReward;
}

void freeChain() {
    Block* cur = chain.genesis;
    while (cur != nullptr) {
        Block* nextBlock = cur->next;
        delete cur;
        cur = nextBlock;
    }
    chain.genesis = nullptr;
    chain.latest = nullptr;
    chain.length = 0;
}

void resetAll() {
    freeChain();
    userCount = 0;
    mempoolCount = 0;
    nextTxId = 1;
    stats = Stats();
    initChain();
}

int findUserByAddress(string address) {
    for (int i = 0; i < userCount; i++) {
        if (users[i].address == address) return i;
    }
    return -1;
}

int findUser(string username) {
    for (int i = 0; i < userCount; i++) {
        if (users[i].username == username) return i;
    }
    return -1;
}

Block* getBlock(int index) {
    Block* cur = chain.genesis;
    while (cur != nullptr) {
        if (cur->blockIndex == index) return cur;
        cur = cur->next;
    }
    return nullptr;
}

void recordRejection(string reason) {
    stats.rejectedCount++;
    if (stats.rejectLogCount < maxRejectLog) {
        stats.rejectLog[stats.rejectLogCount] = reason;
        stats.rejectLogCount++;
    }
}
