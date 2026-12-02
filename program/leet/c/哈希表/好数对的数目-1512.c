/**
  1512. 好数对的数目
  简单
  相关标签
  premium lock icon
  相关企业
  提示
  给你一个整数数组 nums 。

  如果一组数字 (i,j) 满足 nums[i] == nums[j] 且 i < j ，就可以认为这是一组 好数对 。

  返回好数对的数目。



  示例 1：

  输入：nums = [1,2,3,1,1,3]
  输出：4
  解释：有 4 组好数对，分别是 (0,3), (0,4), (3,4), (2,5) ，下标从 0 开始
  示例 2：

  输入：nums = [1,1,1,1]
  输出：6
  解释：数组中的每组数字都是好数对
  示例 3：

  输入：nums = [1,2,3]
  输出：0


  提示：

  1 <= nums.length <= 100
  1 <= nums[i] <= 100
 */
#include <stdio.h>
#include <stdlib.h>
int numIdenticalPairs(int* nums, int numsSize) {
    int i,ret = 0,hash_map[101] = {0};
    for(i = 0;i < numsSize;++i)
        hash_map[nums[i]]++;
    for(i = 1;i < 101;++i)
        if(hash_map[i] > 1)
            ret += hash_map[i] * (hash_map[i] - 1) / 2;
    return ret;
}

int main(){
    int nums[] = {1, 2, 3, 1, 1, 3};
    int numsSize = 6;
    fprintf(stdout,"%d\n",numIdenticalPairs(nums,numsSize));
    exit(0);
}
