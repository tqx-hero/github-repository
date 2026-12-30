/**
  1832. 判断句子是否为全字母句
  ￼
  简单
  ￼
  相关标签
  ￼
  相关企业
  ￼
  提示
  ￼
  全字母句 指包含英语字母表中每个字母至少一次的句子。
  给你一个仅由小写英文字母组成的字符串 sentence ，请你判断 sentence 是否为 全字母句 。
  如果是，返回 true ；否则，返回 false 。 
  原文
  C
  示例 1：
  输入：
  sentence = "thequickbrownfoxjumpsoverthelazydog"
  输出：
  true
  解释：sentence
  包含英语字母表中每个字母至少一次。
  示例 2：
  输入：
  sentence = "leetcode"
  输出：
  false
   提示：
  • 1 <= sentence.length <= 1000
  • sentence 由小写英语字母组成
 */
#include <stdio.h>
#include <stdlib.h>

bool checkIfPangram(char* sentence) {
    int charcache[26] = {0},i;
    while(*sentence)
        charcache[*sentence++ - 'a']++;
    for(i = 0; i < 26 ;++i)
        if(charcache[i] == 0)
            break;
    return i == 26;
}

int main(){
    char* sentence = "thequickbrownfoxjumpsoverthelazydog";
    fprintf(stdout,"%d\n",checkIfPangram(sentence));
    exit(0);
}
