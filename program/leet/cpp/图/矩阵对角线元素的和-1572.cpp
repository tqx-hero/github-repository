/**
  1572. 矩阵对角线元素的和
  简单
  相关标签
  premium lock icon
  相关企业
  提示
  给你一个正方形矩阵 mat，请你返回矩阵对角线元素的和。

  请你返回在矩阵主对角线上的元素和副对角线上且不在主对角线上元素的和。



  示例  1：



  输入：mat = [[1,2,3],
  [4,5,6],
  [7,8,9]]
  输出：25
  解释：对角线的和为：1 + 5 + 9 + 3 + 7 = 25
  请注意，元素 mat[1][1] = 5 只会被计算一次。
  示例  2：

  输入：mat = [[1,1,1,1],
  [1,1,1,1],
  [1,1,1,1],
  [1,1,1,1]]
  输出：8
  示例 3：

  输入：mat = [[5]]
  输出：5


  提示：

  n == mat.length == mat[i].length
  1 <= n <= 100
  1 <= mat[i][j] <= 100
 */
#include <vector>
#include <iostream>
using namespace std;

class Solution {
    public:
        int diagonalSum(vector<vector<int>>& mat) {
            size_t size = mat.size();
            int i,ret = 0,j;
            for(i = 0;i < size;++i)
                ret += mat[i][i];

            for(i = 0,j = size - 1;i < size;++i,--j)
                ret += mat[i][j];

            if(size % 2)
                ret -= mat[size / 2][size / 2];
            return ret;
        }
};

int main(){

    exit(0);
}
