#include<iostream>
#include<string>
#include<cmath>
using namespace std;

struct user_account{
    string username;
    string pin_seal;
    double balance;
    int daily_limit;
};
struct blocks{
    int block_index;
    string sender;
    string reciever;
    double amount;
    string previous_hash;
    int nonce;
    string hash;
    blocks*next;
};
// used to generateseal .
string generateSeal(string text, int seed) {
    unsigned long long seal = seed;
    seal *= seal;
    unsigned long long multiplier = (4597582101316761ULL ^ seal) | 1;
    for (int i = 0; i < text.length(); i++) {
        seal = seal ^ (unsigned char)(text[i]);
        seal = seal * multiplier;
    }
    seal ^= seal >> 33;
    seal = seal % 10000000000000000ULL;
    string finalSeal = to_string(seal);
    while (finalSeal.length() < 16) {
        finalSeal = '0' + finalSeal;
    }
    return finalSeal;
}
// Rule engine to check conditions to fulfill.
bool rule_engine(blocks*head,double amount,user_account&sender,int block_index){
    if(isnan(amount)||amount<=0||amount>sender.balance){
        cout<<"INVALID INPUT or INSUFFICIENT BALANCE"<<endl;
        return false;
    }
    int current_day=block_index/10;
    int last_senderblock=-1;
    double spent_today=0.0;
    blocks*current=head;
    while(current!=nullptr){
        if(current->block_index/10==current_day&&current->sender==sender.username){
            spent_today+=current->amount;
        }
        current=current->next;
    }
    if(last_senderblock!=-1&&(block_index-last_senderblock<2)){
        int wait_blocks=2-(block_index-last_senderblock);
        cout<<"COOLDOWN PERIOD FOR: "<<sender.username<<endl;
        cout<<"PLEASE WAIT FOR:"<<wait_blocks<<endl;
        return false;
    }
    if((spent_today+amount)>sender.daily_limit){
        cout<<"TRANSACTION BLOCKED DUE TO DAILY LIMIT"<<endl;
        return false;
    }
    const double min_balance=1000;
    if((sender.balance-amount)<min_balance){
        cout<<"TRANSACTION BLOCKED DUE TO THE MINIMUM BALANCE REQUIREMENT"<<endl;
        return false;
    }
    return true;
}
// use for nonces to mine block.
void mine_block(blocks*newblock,int difficulty,int seed){
    string target(difficulty,'0');
    newblock->nonce=0;
    while(true){
        string rawdata=to_string(newblock->block_index)+"|"+newblock->sender+"|"+newblock->reciever+"|"+to_string(newblock->amount)+"|"+to_string(newblock->nonce)+"|"+newblock->previous_hash;
        newblock->hash=generateSeal(rawdata,seed);
        if(newblock->hash.substr(0,difficulty)==target){
            break;
        }
        newblock->nonce++;
    }
}
// Add blocks in the string and link them
bool add_block(blocks chainarray[],int maxsize,int &count,blocks*&head,blocks*&tail,user_account &sender,user_account &reciever,string entered_pin,double amount,int seed){
     if(chainarray==nullptr){
        cout<<"ERROR: CHAIN ARRAY IS NULL"<<endl;
        return false;
    }
    if(sender.username.empty()||reciever.username.empty()){
        cout<<"ERROR: USERNAME CANNOT BE EMPTY"<<endl;
        return false;
    }
    if(entered_pin.empty()){
        cout<<"ERROR: PIN CANNOT BE EMPTY"<<endl;
        return false;
    }
    if(sender.username==reciever.username){
        cout<<"ERROR:Sender and reciever must not the same"<<endl;
        return false;
    }
      if(generateSeal(entered_pin,seed)!=sender.pin_seal){
        cout<<"ERROR:WRONG PIN ENTERED"<<endl;
        return false;
    }
    if(!rule_engine(head, amount,sender, count)){
        return false;
    }

    if(count>=maxsize){
        cout<<"Chain capacity reached"<<endl;
        return false;
    }
    blocks*newblock=&chainarray[count];
    newblock->block_index=count;
    newblock->sender=sender.username;
    newblock->reciever=reciever.username;
    newblock->amount=amount;
    newblock->nonce=0;
    newblock->next=nullptr;
    newblock->previous_hash=(tail==nullptr)?"0000000000000000":tail->hash;
    mine_block(newblock,2,seed);
    if(head==nullptr){
        head=newblock;
        tail=newblock;
    }
    else{
        tail->next=newblock;
        tail=newblock;
    }
    sender.balance-=amount;
    reciever.balance+=amount;
    count++;
    return true;
}