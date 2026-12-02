/**
  1550. 存在连续三个奇数的数组
  简单
  相关标签
  premium lock icon
  相关企业
  提示
  给你一个整数数组 arr，请你判断数组中是否存在连续三个元素都是奇数的情况：如果存在，请返回 true ；否则，返回 false 。



  示例 1：

  输入：arr = [2,6,4,1]
  输出：false
  解释：不存在连续三个元素都是奇数的情况。
  示例 2：

  输入：arr = [1,2,34,3,4,5,7,23,12]
  输出：true
  解释：存在连续三个元素都是奇数的情况，即 [5,7,23] 。


  提示：

  1 <= arr.length <= 1000
  1 <= arr[i] <= 1000
 */
#include <stdio.h>
#include <stdlib.h>

bool threeConsecutiveOdds(int* arr, int arrSize) {
    int i,cnt = 0,ret = 0;
    for(i = 0 ; i < arrSize ;++i)
    {
        if(cnt >= 3)
            return true;
        if(arr[i] % 2)
            cnt++;
        else
            cnt = 0;
    }
    return cnt >= 3;
}

int main(){
    int arr[] = {1, 2, 34, 3, 4, 5, 7, 23, 12};
    int arrSize = 9;
    fprintf(stdout,"%d\n",threeConsecutiveOdds(arr,arrSize));
    exit(0);
}
