CÁC THUẬT TOÁN CẤU TRÚC DỮ LIỆU VÀ GIẢI THUẬT (DSA)

Thuật toán sắp xếp
1. Bubble Sort (Sắp xếp nổi bọt)
2. Merge Sort (Sắp xếp trộn)
3. Selection Sort (Sắp xếp chọn)
4. Insertion Sort (Sắp xếp chèn)
5. Quick Sort (Sắp xếp nhanh)
6. Heap Sort (Sắp xếp vun đống)
7. Counting Sort (Sắp xếp đếm)

Thuật toán tìm kiếm
1. Linear Search (Tìm kiếm tuyến tính)
2. Binary Search (Tìm kiếm nhị phân)
3. Jump Search (Tìm kiếm nhảy bước)
4. Interpolation Search (Tìm kiếm nội suy)
5. Exponential Search (Tìm kiếm lũy thừa)
6. Ternary Search (Tìm kiếm tam phân)

Thuật toán quy hoạch động
1. Dãy Fibonacci
2. Bài toán cái túi 0/1 (0/1 Knapsack)
3. Dãy con chung dài nhất (LCS)
4. Dãy con tăng dài nhất (LIS)
5. Nhân chuỗi ma trận (Matrix Chain Multiplication)
6. Khoảng cách chỉnh sửa (Edit Distance / Levenshtein Distance)

Thuật toán đồ thị
1. Tìm kiếm theo chiều sâu (DFS)
2. Tìm kiếm theo chiều rộng (BFS)
3. Thuật toán Dijkstra
4. Thuật toán Bellman-Ford
5. Thuật toán Floyd-Warshall
6. Thuật toán tìm kiếm A*
7. Thuật toán Kruskal
8. Thuật toán Prim
9. Thuật toán Tarjan (SCC)
10. Thuật toán Kosaraju (SCC)
11. Phát hiện chu trình (có hướng và vô hướng)

Thuật toán tham lam
1. Bài toán chọn hoạt động (Activity Selection)
2. Thuật toán Kruskal
3. Thuật toán Prim

Thuật toán quay lui
1. Bài toán N quân hậu (N-Queens)
2. Giải Sudoku

Thuật toán toán học
1. Thuật toán Euclid (ƯCLN)
2. Sàng Eratosthenes
3. Lũy thừa mô-đun (Modular Exponentiation)

Thuật toán trên cây
1. Duyệt cây (In-order, Pre-order, Post-order)
2. Cây nhị phân tìm kiếm (BST): Chèn, Xóa, Tìm kiếm
3. Tổ tiên chung thấp nhất (LCA)
4. Cây AVL (BST tự cân bằng)

Thuật toán sắp xếp
Thuật toán tìm kiếm
Thuật toán đồ thị
Thuật toán quy hoạch động
Thuật toán tham lam
Thuật toán quay lui
Thuật toán toán học
Thuật toán trên cây

## <p align="center">Thuật toán sắp xếp</p>

**1. Bubble Sort (Sắp xếp nổi bọt)**

**Lý thuyết:**

Bubble Sort là một thuật toán sắp xếp đơn giản dựa trên phép so sánh. Thuật toán lặp đi lặp lại việc duyệt qua danh sách, so sánh các phần tử kề nhau và hoán đổi chúng nếu chúng sai thứ tự. Quá trình này được lặp lại cho đến khi danh sách được sắp xếp.

Thuật toán được gọi là **Bubble Sort** (sắp xếp nổi bọt) vì các phần tử nhỏ hơn "nổi" dần lên đầu danh sách, còn các phần tử lớn hơn "chìm" xuống cuối.

**Thuật toán:**
1. Bắt đầu từ phần tử đầu tiên, so sánh nó với phần tử kế tiếp.
2. Nếu phần tử hiện tại lớn hơn phần tử kế tiếp, hoán đổi chúng.
3. Chuyển sang phần tử tiếp theo và lặp lại quá trình cho tất cả các phần tử.
4. Tiếp tục quá trình cho đến khi không còn cần hoán đổi nữa, nghĩa là danh sách đã được sắp xếp.

**Code (Java):**
```java 

public class BubbleSort { 
    public static void bubbleSort(int[] arr) { 
        int n = arr.length; 
        boolean swapped; 
        for (int i = 0; i < n - 1; i++) { 
            swapped = false; 
            for (int j = 0; j < n - i - 1; j++) { 
                if (arr[j] > arr[j + 1]) { 
                    // Swap arr[j] and arr[j + 1] 
                    int temp = arr[j]; 
                    arr[j] = arr[j + 1]; 
                    arr[j + 1] = temp; 
                    swapped = true; 
                } 
            } 
            // If no two elements were swapped, break 
            if (!swapped) break; 
        } 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {5, 1, 4, 2, 8}; 
        bubbleSort(arr); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        }
    }
} 
```
**Độ phức tạp thời gian:**
- Trường hợp tốt nhất: O(n) (khi danh sách đã được sắp xếp sẵn)
- Trường hợp trung bình: O(n²)
- Trường hợp xấu nhất: O(n²)

**2. Binary Search (Tìm kiếm nhị phân)**

**Lý thuyết:**

Binary Search là một thuật toán tìm kiếm hiệu quả, hoạt động trên mảng đã sắp xếp. Thuật toán liên tục chia đôi khoảng tìm kiếm. Nếu giá trị cần tìm nhỏ hơn phần tử ở giữa khoảng, thu hẹp khoảng tìm kiếm về nửa dưới; ngược lại, thu hẹp về nửa trên.

**Thuật toán:**
1. Bắt đầu với hai con trỏ low và high, biểu diễn phạm vi tìm kiếm hiện tại.
2. Tìm phần tử ở giữa: mid = (low + high) / 2.
3. Nếu phần tử ở giữa bằng giá trị cần tìm, trả về chỉ số.
4. Nếu giá trị cần tìm nhỏ hơn phần tử ở giữa, đặt con trỏ high thành mid - 1.
5. Nếu giá trị cần tìm lớn hơn phần tử ở giữa, đặt con trỏ low thành mid + 1.
6. Lặp lại quá trình cho đến khi low > high.

**Code (Java):**
```java 
 
public class BinarySearch { 
    public static int binarySearch(int[] arr, int target) { 
        int low = 0, high = arr.length - 1; 
         
        while (low <= high) { 
            int mid = low + (high - low) / 2; // Avoid overflow

if (arr[mid] == target) { 
                return mid;  // Target found 
            } else if (arr[mid] < target) { 
                low = mid + 1;  // Search the right half 
            } else { 
                high = mid - 1;  // Search the left half 
            } 
        } 
        return -1;  // Target not found 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {1, 3, 5, 7, 9, 11}; 
        int target = 7; 
        int result = binarySearch(arr, target); 
         
        if (result == -1) { 
            System.out.println("Element not found."); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1) (nếu phần tử nằm ngay ở giữa)
- Trường hợp trung bình/xấu nhất: O(log n)

**3. Merge Sort (Sắp xếp trộn)**

**Lý thuyết:**

Merge Sort là một thuật toán Chia để trị (Divide and Conquer). Thuật toán chia mảng đầu vào thành hai nửa, sắp xếp đệ quy hai nửa đó, rồi trộn chúng lại để tạo thành mảng đã sắp xếp.

**Thuật toán:**
1. Chia mảng chưa sắp xếp thành hai nửa.
2. Sắp xếp đệ quy cả hai nửa.
3. Trộn hai nửa lại với nhau.

**Code (Java):**
```java 
 
public class MergeSort { 
    public static void mergeSort(int[] arr, int left, int right) { 
        if (left < right) { 
            int mid = (left + right) / 2; 
             
            // Sort first and second halves 
            mergeSort(arr, left, mid); 
            mergeSort(arr, mid + 1, right); 
             
            // Merge sorted halves 
            merge(arr, left, mid, right); 
        } 
    } 
     
    public static void merge(int[] arr, int left, int mid, int right) { 
        int n1 = mid - left + 1; 
        int n2 = right - mid; 
         
        // Create temporary arrays 
        int[] L = new int[n1]; 
        int[] R = new int[n2];

        // Copy data to temp arrays 
        for (int i = 0; i < n1; i++) L[i] = arr[left + i]; 
        for (int j = 0; j < n2; j++) R[j] = arr[mid + 1 + j]; 
         
        // Merge the temp arrays 
        int i = 0, j = 0; 
        int k = left; 
        while (i < n1 && j < n2) { 
            if (L[i] <= R[j]) { 
                arr[k] = L[i]; 
                i++; 
            } else { 
                arr[k] = R[j]; 
                j++; 
            } 
            k++; 
        } 
         
        // Copy remaining elements of L[] and R[] 
        while (i < n1) { 
            arr[k] = L[i]; 
            i++; 
            k++; 
        } 
        while (j < n2) { 
            arr[k] = R[j]; 
            j++; 
            k++;
        }
    } 
 
    public static void main(String[] args) { 
        int[] arr = {12, 11, 13, 5, 6, 7}; 
        mergeSort(arr, 0, arr.length - 1); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(n log n)
- Trường hợp trung bình: O(n log n)
- Trường hợp xấu nhất: O(n log n)

**4. Dãy Fibonacci (Quy hoạch động)**

**Lý thuyết:**

Dãy Fibonacci là một dãy số trong đó mỗi số bằng tổng của hai số đứng trước nó. Cách tiếp cận quy hoạch động tránh việc tính lại các giá trị Fibonacci bằng cách lưu trữ kết quả của các bài toán con.

**Thuật toán:**
1. Dùng một mảng để lưu các giá trị Fibonacci.
2. Bắt đầu với các trường hợp cơ sở: Fib(0) = 0, Fib(1) = 1.
3. Với mỗi giá trị tiếp theo, tính Fib(n) = Fib(n-1) + Fib(n-2) và lưu lại.

**Code (Java):**
```java 
 
public class FibonacciDP { 
    public static int fibonacci(int n) {

        if (n <= 1) { return n; }
         
        int[] fib = new int[n + 1]; 
        fib[0] = 0; 
        fib[1] = 1; 
         
        for (int i = 2; i <= n; i++) { 
            fib[i] = fib[i - 1] + fib[i - 2]; 
        } 
         
        return fib[n]; 
    } 
 
    public static void main(String[] args) { 
        int n = 10; 
        System.out.println("Fibonacci of " + n + " is: " + fibonacci(n)); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n)
- Độ phức tạp không gian: O(n)

**5. Selection Sort (Sắp xếp chọn)**

**Lý thuyết:**

Selection Sort là một thuật toán sắp xếp đơn giản dựa trên phép so sánh. Thuật toán lặp lại việc chọn phần tử nhỏ nhất trong phần chưa sắp xếp của mảng và hoán đổi nó với phần tử đầu tiên của phần chưa sắp xếp. Quá trình này tiếp tục cho đến khi toàn bộ mảng được sắp xếp.

**Thuật toán:**

1. Bắt đầu từ phần tử đầu tiên và duyệt mảng để tìm phần tử nhỏ nhất.
2. Hoán đổi phần tử nhỏ nhất với phần tử đầu tiên.
3. Chuyển sang vị trí tiếp theo và lặp lại quá trình cho đến khi mảng được sắp xếp.

**Code (Java):**
```java 
 
public class SelectionSort { 
    public static void selectionSort(int[] arr) { 
        int n = arr.length; 
         
        for (int i = 0; i < n - 1; i++) { 
            int minIndex = i; 
             
            // Find the minimum element in the unsorted portion 
            for (int j = i + 1; j < n; j++) { 
                if (arr[j] < arr[minIndex]) { 
                    minIndex = j; 
                } 
            } 
             
            // Swap the found minimum element with the first element 
            int temp = arr[minIndex]; 
            arr[minIndex] = arr[i]; 
            arr[i] = temp; 
        } 
    } 
 
    public static void main(String[] args) {
        int[] arr = {64, 25, 12, 22, 11}; 
        selectionSort(arr); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(n²)
- Trường hợp trung bình: O(n²)
- Trường hợp xấu nhất: O(n²)

**6. Insertion Sort (Sắp xếp chèn)**

**Lý thuyết:**

Insertion Sort là một thuật toán sắp xếp dựa trên phép so sánh, xây dựng mảng kết quả đã sắp xếp từng phần tử một. Trên danh sách lớn, thuật toán này kém hiệu quả hơn nhiều so với các thuật toán nâng cao như Quick Sort, Heap Sort hay Merge Sort, nhưng lại hiệu quả với các tập dữ liệu nhỏ.

**Thuật toán:**
1. Bắt đầu từ phần tử thứ hai, so sánh nó với các phần tử đứng trước và chèn nó vào đúng vị trí.
2. Lặp lại quá trình cho tất cả các phần tử, chèn từng phần tử vào đúng vị trí trong phần đã sắp xếp của mảng.

**Code (Java):**
```java 
 
public class InsertionSort { 
    public static void insertionSort(int[] arr) { 
        int n = arr.length; 
         
        for (int i = 1; i < n; i++) { 
            int key = arr[i];
            int j = i - 1; 
             
            // Move elements of arr[0..i-1], that are greater than key, to one position ahead 
            while (j >= 0 && arr[j] > key) { 
                arr[j + 1] = arr[j]; 
                j = j - 1; 
            } 
            arr[j + 1] = key; 
        } 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {12, 11, 13, 5, 6}; 
        insertionSort(arr); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(n) (khi danh sách đã được sắp xếp sẵn)
- Trường hợp trung bình: O(n²)
- Trường hợp xấu nhất: O(n²)

**7. Quick Sort (Sắp xếp nhanh)**

**Lý thuyết:**

Quick Sort là một thuật toán sắp xếp hiệu quả, dựa trên phép so sánh và theo chiến lược chia để trị. Thuật toán chọn một phần tử làm chốt (pivot) trong mảng và phân hoạch các phần tử còn lại thành hai mảng con, tùy theo chúng nhỏ hơn hay lớn hơn chốt. Sau đó các mảng con được sắp xếp đệ quy.

**Thuật toán:**
1. Chọn một phần tử làm chốt (có thể là phần tử đầu, phần tử cuối hoặc một phần tử ngẫu nhiên).
2. Phân hoạch mảng sao cho các phần tử nhỏ hơn chốt nằm bên trái, các phần tử lớn hơn chốt nằm bên phải.
3. Áp dụng đệ quy quá trình tương tự cho các mảng con bên trái và bên phải của chốt.

**Code (Java):**
```java 
 
public class QuickSort { 
    public static void quickSort(int[] arr, int low, int high) { 
        if (low < high) { 
            int pi = partition(arr, low, high);  // Partitioning index 
             
            // Recursively sort elements before and after partition 
            quickSort(arr, low, pi - 1); 
            quickSort(arr, pi + 1, high); 
        } 
    } 
 
    public static int partition(int[] arr, int low, int high) { 
        int pivot = arr[high];  // Pivot is taken as the last element 
        int i = (low - 1);  // Index of smaller element 
         
        for (int j = low; j < high; j++) { 
            // If the current element is smaller than or equal to the pivot 
            if (arr[j] <= pivot) { 
                i++; 
                // Swap arr[i] and arr[j] 
                int temp = arr[i];

                arr[i] = arr[j]; 
                arr[j] = temp; 
            } 
        } 
         
        // Swap arr[i+1] and arr[high] (or pivot) 
        int temp = arr[i + 1]; 
        arr[i + 1] = arr[high]; 
        arr[high] = temp; 
         
        return i + 1; 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {10, 7, 8, 9, 1, 5}; 
        quickSort(arr, 0, arr.length - 1); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(n log n) (khi chốt chia mảng thành hai phần bằng nhau)
- Trường hợp trung bình: O(n log n)
- Trường hợp xấu nhất: O(n²) (khi chốt chia mảng thành hai phần cực kỳ mất cân bằng)

**8. Heap Sort (Sắp xếp vun đống)**

**Lý thuyết:**

Heap Sort là một thuật toán sắp xếp dựa trên phép so sánh, sử dụng cấu trúc dữ liệu đống nhị phân (binary heap). Thuật toán tương tự Selection Sort ở chỗ phần tử lớn nhất được chọn và đặt vào cuối mảng. Ý tưởng chính là dùng đống để tìm phần tử lớn nhất một cách hiệu quả.

**Thuật toán:**
1. Xây dựng một max-heap từ dữ liệu đầu vào.
2. Ở mỗi bước, lấy phần tử lớn nhất ra khỏi đống (chính là gốc) và vun lại đống.
3. Lặp lại quá trình cho đến khi đống rỗng.

**Code (Java):**
```java 
 
public class HeapSort { 
    public static void heapSort(int[] arr) { 
        int n = arr.length; 
         
        // Build max heap 
        for (int i = n / 2 - 1; i >= 0; i--) { 
            heapify(arr, n, i); 
        } 
         
        // One by one extract elements from heap 
        for (int i = n - 1; i >= 0; i--) { 
            // Move current root to end 
            int temp = arr[0]; 
            arr[0] = arr[i]; 
            arr[i] = temp; 
             
            // Call max heapify on the reduced heap 
            heapify(arr, i, 0); 
        }
    } 
 
    public static void heapify(int[] arr, int n, int i) { 
        int largest = i;  // Initialize largest as root 
        int left = 2 * i + 1;  // Left child 
        int right = 2 * i + 2;  // Right child 
         
        // If left child is larger than root 
        if (left < n && arr[left] > arr[largest]) { 
            largest = left; 
        } 
         
        // If right child is larger than largest so far 
        if (right < n && arr[right] > arr[largest]) { 
            largest = right; 
        } 
         
        // If largest is not root 
        if (largest != i) { 
            int swap = arr[i]; 
            arr[i] = arr[largest]; 
            arr[largest] = swap; 
             
            // Recursively heapify the affected subtree 
            heapify(arr, n, largest); 
        } 
    } 
 
    public static void main(String[] args) {
        int[] arr = {12, 11, 13, 5, 6, 7}; 
        heapSort(arr); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(n log n)
- Trường hợp trung bình: O(n log n)
- Trường hợp xấu nhất: O(n log n)

**9. Counting Sort (Sắp xếp đếm)**

**Lý thuyết:**

Counting Sort là một thuật toán sắp xếp không dựa trên phép so sánh. Thuật toán đếm số lần xuất hiện của từng giá trị phân biệt trong mảng đầu vào. Sau đó, các số đếm này được dùng để đặt các phần tử vào đúng vị trí trong mảng đã sắp xếp.

**Thuật toán:**
1. Tìm giá trị lớn nhất và nhỏ nhất trong mảng.
2. Tạo một mảng đếm để lưu số lần xuất hiện của từng giá trị.
3. Tính số đếm tích lũy để xác định vị trí của từng phần tử.
4. Xây dựng mảng đã sắp xếp dựa vào mảng đếm.

**Code (Java):**
```java 

public class CountingSort { 
    public static void countingSort(int[] arr) { 
        int n = arr.length; 
        int max = getMax(arr);  // Get maximum value in the array

        // Create count array 
        int[] count = new int[max + 1]; 
         
        // Store count of each element 
        for (int i = 0; i < n; i++) { 
            count[arr[i]]++; 
        } 
         
        // Build the sorted array 
        int index = 0; 
        for (int i = 0; i <= max; i++) { 
            while (count[i] > 0) { 
                arr[index++] = i; 
                count[i]--; 
            } 
        } 
    } 
 
    public static int getMax(int[] arr) { 
        int max = arr[0]; 
        for (int i = 1; i < arr.length; i++) { 
            if (arr[i] > max) { 
                max = arr[i]; 
            } 
        } 
        return max; 
    } 
 
    public static void main(String[] args) {

    int[] arr = {4, 2, 2, 8, 3, 3, 1}; 
        countingSort(arr); 
        for (int i : arr) { 
            System.out.print(i + " "); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(n + k) (với k là miền giá trị của dữ liệu đầu vào)
- Trường hợp trung bình: O(n + k)
- Trường hợp xấu nhất: O(n + k)

## <p align=center>Thuật toán tìm kiếm</p>

**1. Linear Search (Tìm kiếm tuyến tính)**

**Lý thuyết:**

Tìm kiếm tuyến tính là một thuật toán tìm kiếm đơn giản, kiểm tra lần lượt từng phần tử trong mảng cho đến khi tìm thấy phần tử cần tìm hoặc đã duyệt hết danh sách.

**Thuật toán:**
1. Bắt đầu từ phần tử đầu tiên và so sánh nó với giá trị cần tìm.
2. Nếu phần tử khớp với giá trị cần tìm, trả về chỉ số.
3. Nếu đã đến cuối mảng mà không tìm thấy, trả về -1 (không tìm thấy).

**Code (Java):**
```java 
 
public class LinearSearch { 
    public static int linearSearch(int[] arr, int target) { 
        for (int i = 0; i < arr.length; i++) { 
            if (arr[i] == target) {
                return i;  // Return the index of the target 
            } 
        } 
        return -1;  // Return -1 if target is not found 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {10, 23, 45, 70, 11, 15}; 
        int target = 70; 
        int result = linearSearch(arr, target); 
        if (result == -1) { 
            System.out.println("Element not found"); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1) (khi giá trị cần tìm là phần tử đầu tiên)
- Trường hợp trung bình: O(n)
- Trường hợp xấu nhất: O(n)

**2. Binary Search (Tìm kiếm nhị phân)**

**Lý thuyết:**

Tìm kiếm nhị phân là một thuật toán tìm kiếm hiệu quả, hoạt động trên mảng đã sắp xếp. Thuật toán liên tục chia đôi mảng, kiểm tra xem phần tử ở giữa có phải giá trị cần tìm không, hay giá trị đó nằm ở nửa trái hoặc nửa phải.

**Thuật toán:**
1. So sánh giá trị cần tìm với phần tử ở giữa mảng.
2. Nếu giá trị cần tìm bằng phần tử ở giữa, trả về chỉ số.
3. Nếu giá trị cần tìm nhỏ hơn phần tử ở giữa, lặp lại việc tìm kiếm ở nửa trái.
4. Nếu giá trị cần tìm lớn hơn phần tử ở giữa, lặp lại việc tìm kiếm ở nửa phải.

**Code (Java):**
```java 
 
public class BinarySearch { 
    public static int binarySearch(int[] arr, int target) { 
        int left = 0; 
        int right = arr.length - 1; 
         
        while (left <= right) { 
            int mid = left + (right - left) / 2;  // Avoids overflow 
             
            // Check if target is at the mid 
            if (arr[mid] == target) { 
                return mid; 
            } 
             
            // If target is smaller than mid, ignore the right half 
            if (arr[mid] > target) { 
                right = mid - 1; 
            } 
            // If target is larger than mid, ignore the left half 
            else { 
                left = mid + 1; 
            } 
        }          
        return -1;  // Return -1 if the target is not found
} 
 
    public static void main(String[] args) { 
        int[] arr = {2, 3, 4, 10, 40}; 
        int target = 10; 
        int result = binarySearch(arr, target); 
        if (result == -1) { 
            System.out.println("Element not found"); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1) (khi phần tử ở giữa chính là giá trị cần tìm)
- Trường hợp trung bình: O(log n)
- Trường hợp xấu nhất: O(log n)

**3. Jump Search (Tìm kiếm nhảy bước)**

**Lý thuyết:**

Jump Search là một thuật toán tìm kiếm trên mảng đã sắp xếp. Thuật toán nhảy về phía trước theo một số bước cố định (kích thước khối), và khi tìm được khối có thể chứa giá trị cần tìm, nó thực hiện tìm kiếm tuyến tính trong khối đó.

**Thuật toán:**
1. Nhảy về phía trước theo kích thước khối cố định (sqrt(n)).
2. Khi tìm được khối có thể chứa giá trị cần tìm, thực hiện tìm kiếm tuyến tính trong khối đó.
3. Nếu tìm thấy, trả về chỉ số; ngược lại, trả về -1.

**Code (Java):**
```java

public class JumpSearch { 
    public static int jumpSearch(int[] arr, int target) { 
        int n = arr.length; 
        int step = (int) Math.sqrt(n);  // Block size 
        int prev = 0; 
         
        // Jump ahead by block size 
        while (arr[Math.min(step, n) - 1] < target) { 
            prev = step; 
            step += (int) Math.sqrt(n); 
            if (prev >= n) { 
                return -1; 
            } 
        } 
         
        // Linear search within the block 
        for (int i = prev; i < Math.min(step, n); i++) { 
            if (arr[i] == target) { 
                return i; 
            } 
        } 
        return -1;  // Target not found 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}; 
        int target = 8;

int result = jumpSearch(arr, target); 
        if (result == -1) { 
            System.out.println("Element not found"); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1)
- Trường hợp trung bình: O(√n)
- Trường hợp xấu nhất: O(√n)

**4. Interpolation Search (Tìm kiếm nội suy)**

**Lý thuyết:**

Interpolation Search là một biến thể cải tiến của tìm kiếm nhị phân dành cho dữ liệu phân bố đều. Thuật toán ước lượng vị trí của giá trị cần tìm dựa trên quan hệ giữa giá trị đó với hai đầu mút. Ý tưởng là dùng phép nội suy thay vì chia đôi mảng như trong tìm kiếm nhị phân.

**Thuật toán:**
1. Tính vị trí theo công thức:
   pos = low + ((target − arr[low]) × (high − low)) / (arr[high] − arr[low])
2. Nếu giá trị cần tìm khớp với phần tử tại vị trí vừa tính, trả về chỉ số.
3. Nếu giá trị cần tìm nhỏ hơn, tìm ở phần bên trái; ngược lại, tìm ở phần bên phải.
4. Lặp lại quá trình cho đến khi tìm thấy hoặc phạm vi tìm kiếm không còn hợp lệ.

**Code (Java):**
```java 
 
public class InterpolationSearch { 
    public static int interpolationSearch(int[] arr, int target) {

        int low = 0, high = arr.length - 1; 
         
        while (low <= high && target >= arr[low] && target <= arr[high]) { 
            if (low == high) { 
                if (arr[low] == target) { 
                    return low; 
                } 
                return -1; 
            } 
             
            // Estimate the position of the target 
            int pos = low + ((target - arr[low]) * (high - low) / (arr[high] - arr[low])); 
             
            // Check if the target is at the estimated position 
            if (arr[pos] == target) { 
                return pos; 
            } 
             
            // If target is larger, move to the right sub-array 
            if (arr[pos] < target) { 
                low = pos + 1; 
            } 
            // If target is smaller, move to the left sub-array 
            else { 
                high = pos - 1; 
            } 
        } 
         
        return -1;  // Target not found
} 
 
    public static void main(String[] args) { 
        int[] arr = {10, 12, 13, 16, 18, 19, 21, 23, 24, 33, 35}; 
        int target = 18; 
        int result = interpolationSearch(arr, target); 
        if (result == -1) { 
            System.out.println("Element not found"); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1)
- Trường hợp trung bình: O(log log n)
- Trường hợp xấu nhất: O(n)

**5. Exponential Search (Tìm kiếm lũy thừa)**

**Lý thuyết:**

Exponential Search hoạt động trên mảng đã sắp xếp và hữu ích khi không biết trước kích thước mảng. Đầu tiên, thuật toán tìm một phạm vi có thể chứa giá trị cần tìm, sau đó dùng tìm kiếm nhị phân trong phạm vi đó.

**Thuật toán:**
1. Bắt đầu với chỉ số 1 và nhân đôi chỉ số ở mỗi bước cho đến khi tìm được chỉ số mà giá trị tại đó lớn hơn giá trị cần tìm.
2. Thực hiện tìm kiếm nhị phân trong phạm vi [chỉ_số_trước, chỉ_số_hiện_tại].

**Code (Java):**
```java

public class ExponentialSearch { 
    public static int exponentialSearch(int[] arr, int target) { 
        if (arr[0] == target) { 
            return 0;  // If target is at the first position 
        } 
         
        // Find range for binary search by repeated doubling 
        int i = 1; 
        while (i < arr.length && arr[i] <= target) { 
            i = i * 2; 
        } 
         
        // Perform binary search in the found range 
        return binarySearch(arr, i / 2, Math.min(i, arr.length - 1), target); 
    } 
 
    public static int binarySearch(int[] arr, int low, int high, int target) { 
        while (low <= high) { 
            int mid = low + (high - low) / 2; 
             
            if (arr[mid] == target) { 
                return mid; 
            } 
             
            if (arr[mid] < target) { 
                low = mid + 1; 
            } else { 
                high = mid - 1; 
            }
        } 
        return -1;  // Target not found 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100}; 
        int target = 70; 
        int result = exponentialSearch(arr, target); 
        if (result == -1) { 
            System.out.println("Element not found"); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1)
- Trường hợp trung bình: O(log n)
- Trường hợp xấu nhất: O(log n)

**6. Ternary Search (Tìm kiếm tam phân)**

**Lý thuyết:**

Ternary Search tương tự tìm kiếm nhị phân, nhưng thay vì chia mảng thành hai nửa, thuật toán chia mảng thành ba phần. Thuật toán được thực hiện trên mảng đã sắp xếp.

**Thuật toán:**
1. Chia mảng thành ba phần.
2. So sánh giá trị cần tìm với điểm chia thứ nhất và điểm chia thứ hai.
3. Nếu giá trị cần tìm bằng một trong hai điểm chia, trả về chỉ số.
4. Tùy vào kết quả so sánh, tiếp tục tìm kiếm ở một trong ba phần.
5. Lặp lại quá trình cho đến khi tìm thấy hoặc phạm vi tìm kiếm không còn hợp lệ.

**Code (Java):**
```java 
 
public class TernarySearch { 
    public static int ternarySearch(int left, int right, int target, int[] arr) { 
        if (right >= left) { 
            int mid1 = left + (right - left) / 3; 
            int mid2 = right - (right - left) / 3; 
 
            // Check if the target is at mid1 or mid2 
            if (arr[mid1] == target) { 
                return mid1; 
            } 
            if (arr[mid2] == target) { 
                return mid2; 
            } 
 
            // If target is smaller than mid1, search in the left third 
            if (target < arr[mid1]) { 
                return ternarySearch(left, mid1 - 1, target, arr); 
            } 
            // If target is greater than mid2, search in the right third 
            else if (target > arr[mid2]) { 
                return ternarySearch(mid2 + 1, right, target, arr); 
            } 
            // Otherwise, search in the middle third 
            else { 
                return ternarySearch(mid1 + 1, mid2 - 1, target, arr); 
            }
        }
        return -1;  // Target not found 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}; 
        int target = 5; 
        int result = ternarySearch(0, arr.length - 1, target, arr); 
        if (result == -1) { 
            System.out.println("Element not found"); 
        } else { 
            System.out.println("Element found at index: " + result); 
        } 
    } 
} 
```
**Độ phức tạp thời gian:**

- Trường hợp tốt nhất: O(1)
- Trường hợp trung bình: O(log3 n)
- Trường hợp xấu nhất: O(log3 n)


## <p align=center>Thuật toán quy hoạch động</p>

**1. Dãy Fibonacci**

**Lý thuyết:**

Dãy Fibonacci là dãy số trong đó mỗi số bằng tổng của hai số đứng trước nó, bắt đầu từ 0 và 1. Với quy hoạch động, ta lưu lại các kết quả trung gian để tránh tính toán lặp lại.

**Thuật toán:**
1. Tạo một mảng để lưu các số Fibonacci.
2. Khởi tạo hai số Fibonacci đầu tiên.
3. Duyệt qua các số còn lại và điền vào mảng theo công thức:

F(n) = F(n−1) + F(n−2)

**Code (Java):**
```java 
 
public class FibonacciDP { 
    public static int fibonacci(int n) { 
        if (n <= 1) { 
            return n; 
        } 
         
        int[] fib = new int[n + 1]; 
        fib[0] = 0; 
        fib[1] = 1; 
         
        for (int i = 2; i <= n; i++) { 
            fib[i] = fib[i - 1] + fib[i - 2]; 
        } 
         
        return fib[n]; 
    } 
 
    public static void main(String[] args) { 
        int n = 10; 
        System.out.println("Fibonacci number at index " + n + " is: " + fibonacci(n)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n)
- Độ phức tạp không gian: O(n)

**2. Bài toán cái túi 0/1 (0/1 Knapsack)**

**Lý thuyết:**

Trong bài toán cái túi 0/1, cho một tập các đồ vật với trọng lượng và giá trị xác định, mục tiêu là tối đa hóa tổng giá trị mà không vượt quá giới hạn trọng lượng cho trước. Quy hoạch động giúp giải bài toán này bằng cách lưu trữ lời giải của các bài toán con.

**Thuật toán:**
1. Tạo mảng 2 chiều dp[][], trong đó dp[i][j] lưu giá trị lớn nhất khi xét i đồ vật với giới hạn trọng lượng j.
2. Với mỗi đồ vật, quyết định có chọn nó hay không dựa trên sức chứa hiện tại.
3. Trả về giá trị trong bảng ứng với tất cả đồ vật và toàn bộ sức chứa.

**Code (Java):**
```java 
 
public class KnapsackDP { 
    public static int knapsack(int[] weights, int[] values, int capacity) { 
        int n = values.length; 
        int[][] dp = new int[n + 1][capacity + 1]; 
 
        for (int i = 1; i <= n; i++) { 
            for (int w = 1; w <= capacity; w++) { 
                if (weights[i - 1] <= w) { 
                    dp[i][w] = Math.max(values[i - 1] + dp[i - 1][w - weights[i - 1]], dp[i - 1][w]); 
                } else { 
                    dp[i][w] = dp[i - 1][w]; 
                } 
            } 
        }
        return dp[n][capacity]; 
    }
 
    public static void main(String[] args) { 
        int[] weights = {1, 3, 4, 5}; 
        int[] values = {1, 4, 5, 7}; 
        int capacity = 7; 
        System.out.println("Maximum value: " + knapsack(weights, values, capacity)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n * capacity)
- Độ phức tạp không gian: O(n * capacity)

**3. Dãy con chung dài nhất (LCS)**

**Lý thuyết:**

Bài toán Dãy con chung dài nhất (Longest Common Subsequence – LCS) tìm dãy con dài nhất xuất hiện chung trong hai chuỗi. Một bảng quy hoạch động được dùng để lưu lời giải của các bài toán con, giúp tránh tính toán lại.

**Thuật toán:**
1. Tạo bảng 2 chiều dp[][], trong đó dp[i][j] lưu độ dài LCS của hai chuỗi X[0..i-1] và Y[0..j-1].
2. Nếu hai ký tự khớp nhau, cộng 1 vào độ dài LCS của các ký tự trước đó.
3. Ngược lại, lấy giá trị lớn nhất giữa hai LCS khi bỏ đi một ký tự ở một trong hai chuỗi.

**Code (Java):**
```java 
 
public class LCS { 
    public static int lcs(String X, String Y) { 
        int m = X.length();
        int n = Y.length(); 
        int[][] dp = new int[m + 1][n + 1]; 
 
        for (int i = 1; i <= m; i++) { 
            for (int j = 1; j <= n; j++) { 
                if (X.charAt(i - 1) == Y.charAt(j - 1)) { 
                    dp[i][j] = dp[i - 1][j - 1] + 1; 
                } else { 
                    dp[i][j] = Math.max(dp[i - 1][j], dp[i][j - 1]); 
                } 
            } 
        }
        return dp[m][n]; 
    } 
 
    public static void main(String[] args) { 
        String X = "AGGTAB"; 
        String Y = "GXTXAYB"; 
        System.out.println("Length of LCS: " + lcs(X, Y)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(m * n)
- Độ phức tạp không gian: O(m * n)

**4. Dãy con tăng dài nhất (LIS)**

**Lý thuyết:**

Bài toán Dãy con tăng dài nhất (Longest Increasing Subsequence – LIS) yêu cầu tìm dãy con dài nhất của một dãy cho trước mà các phần tử được sắp theo thứ tự tăng dần nghiêm ngặt.

**Thuật toán:**
1. Tạo mảng dp[] để lưu độ dài dãy con tăng dài nhất kết thúc tại mỗi chỉ số.
2. Với mỗi phần tử, so sánh nó với các phần tử đứng trước để kiểm tra xem nó có thể nối dài dãy con hay không.
3. Cập nhật mảng dp[] tương ứng và tìm giá trị lớn nhất.

**Code (Java):**
```java 
 
public class LIS { 
    public static int lis(int[] arr) { 
        int n = arr.length; 
        int[] dp = new int[n]; 
        int maxLength = 1; 
 
        // Initialize dp array with 1 
        for (int i = 0; i < n; i++) { 
            dp[i] = 1; 
        } 
 
        // Build the LIS for each element 
        for (int i = 1; i < n; i++) { 
            for (int j = 0; j < i; j++) { 
                if (arr[i] > arr[j] && dp[i] < dp[j] + 1) { 
                    dp[i] = dp[j] + 1; 
                } 
            } 
            maxLength = Math.max(maxLength, dp[i]); 
        }  
        return maxLength;
    } 
 
    public static void main(String[] args) { 
        int[] arr = {10, 22, 9, 33, 21, 50, 41, 60}; 
        System.out.println("Length of LIS: " + lis(arr)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n^2)
- Độ phức tạp không gian: O(n)

**5. Nhân chuỗi ma trận (Matrix Chain Multiplication)**

**Lý thuyết:**

Bài toán Nhân chuỗi ma trận tìm cách hiệu quả nhất để nhân một dãy ma trận cho trước. Quy hoạch động giúp tìm cách đặt dấu ngoặc tối ưu để giảm thiểu số phép nhân vô hướng.

**Thuật toán:**
1. Tạo mảng 2 chiều dp[][], trong đó dp[i][j] biểu diễn chi phí nhỏ nhất để nhân các ma trận từ i đến j.
2. Dùng cách tiếp cận từ dưới lên (bottom-up) để điền bảng bằng cách xét các vị trí khác nhau để tách dãy ma trận.
3. Trả về giá trị trong bảng ứng với toàn bộ dãy ma trận.

**Code (Java):**
```java 
 
public class MatrixChainMultiplication { 
    public static int matrixChainOrder(int[] p) { 
        int n = p.length; 
        int[][] dp = new int[n][n]; 
 
        // dp[i][i] is 0 because we need 0 multiplications for a single matrix
        for (int i = 1; i < n; i++) { dp[i][i] = 0; } 
 
        for (int len = 2; len < n; len++) { // len is the chain length 
            for (int i = 1; i < n - len + 1; i++) { 
                int j = i + len - 1; 
                dp[i][j] = Integer.MAX_VALUE; 
                for (int k = i; k < j; k++) { 
                    int cost = dp[i][k] + dp[k + 1][j] + p[i - 1] * p[k] * p[j]; 
                    if (cost < dp[i][j]) { 
                        dp[i][j] = cost; 
                    } 
                } 
            } 
        }
        return dp[1][n - 1]; 
    } 
 
    public static void main(String[] args) { 
        int[] arr = {1, 2, 3, 4}; 
        System.out.println("Minimum number of multiplications: " + matrixChainOrder(arr)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n^3)
- Độ phức tạp không gian: O(n^2)

**6. Khoảng cách chỉnh sửa (Edit Distance / Levenshtein Distance)**

**Lý thuyết:**

Bài toán Khoảng cách chỉnh sửa tìm số phép biến đổi ít nhất (chèn, xóa và thay thế) cần thiết để biến một chuỗi thành chuỗi khác. Quy hoạch động lưu lời giải của các bài toán con và giúp tối thiểu hóa số phép biến đổi.

**Thuật toán:**
1. Tạo bảng 2 chiều dp[][], trong đó dp[i][j] biểu diễn khoảng cách chỉnh sửa giữa hai chuỗi con có độ dài i và j.
2. Nếu hai ký tự giống nhau, không cần phép biến đổi nào. Ngược lại, thực hiện chèn, xóa hoặc thay thế.
3. Điền bảng và trả về giá trị cuối cùng.

**Code (Java):**
```java 
 
public class EditDistance { 
    public static int editDistance(String s1, String s2) { 
        int m = s1.length(); 
        int n = s2.length(); 
        int[][] dp = new int[m + 1][n + 1]; 
 
        for (int i = 0; i <= m; i++) { 
            for (int j = 0; j <= n; j++) { 
                if (i == 0) { 
                    dp[i][j] = j;  // Insert all characters 
                } else if (j == 0) { 
                    dp[i][j] = i;  // Remove all characters 
                } else if (s1.charAt(i - 1) == s2.charAt(j - 1)) { 
                    dp[i][j] = dp[i - 1][j - 1];  // No operation 
                } else { 
                    dp[i][j] = 1 + Math.min(dp[i - 1][j], // Remove 
                                  Math.min(dp[i][j - 1], // Insert

                    dp[i - 1][j - 1])); // Replace 
                } 
            } 
        }
        return dp[m][n]; 
    } 
 
    public static void main(String[] args) { 
        String s1 = "sunday"; 
        String s2 = "saturday"; 
        System.out.println("Edit Distance: " + editDistance(s1, s2)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(m * n)
- Độ phức tạp không gian: O(m * n)

## <p align=center>Thuật toán đồ thị</p>

**1. Tìm kiếm theo chiều sâu (DFS)**

**Lý thuyết:**

DFS là một thuật toán duyệt đồ thị, bắt đầu tại một đỉnh được chọn và đi sâu nhất có thể theo từng nhánh trước khi quay lui. Thuật toán dùng ngăn xếp (tường minh hoặc thông qua đệ quy) để theo dõi các đỉnh đã thăm.

**Thuật toán:**
1. Bắt đầu tại một đỉnh được chọn, đánh dấu đã thăm.
2. Đệ quy khám phá các đỉnh kề chưa được thăm.
3. Khi tất cả các đỉnh kề đã được thăm, quay lui.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class DFS { 
    public static void dfs(int node, boolean[] visited, List<List<Integer>> adj) { 
        visited[node] = true; 
        System.out.print(node + " "); 
 
        for (int neighbor : adj.get(node)) { 
            if (!visited[neighbor]) { 
                dfs(neighbor, visited, adj); 
            } 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 6; 
        List<List<Integer>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        } 
 
        adj.get(0).add(1); 
        adj.get(0).add(2); 
        adj.get(1).add(0); 
        adj.get(1).add(3); 

        adj.get(2).add(0); 
        adj.get(2).add(3);

        adj.get(3).add(1); 
        adj.get(3).add(2); 
        adj.get(3).add(4); 

        adj.get(4).add(3); 
        adj.get(4).add(5); 
        adj.get(5).add(4); 
 
        boolean[] visited = new boolean[V]; 
        System.out.println("DFS traversal:"); 
        dfs(0, visited, adj); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V + E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V)

**2. Tìm kiếm theo chiều rộng (BFS)**

**Lý thuyết:**

BFS là một thuật toán duyệt đồ thị, khám phá tất cả các đỉnh kề ở mức độ sâu hiện tại trước khi chuyển sang các đỉnh ở mức tiếp theo. Thuật toán dùng hàng đợi để duyệt các đỉnh theo từng mức.

**Thuật toán:**
1. Bắt đầu tại đỉnh được chọn, đưa nó vào hàng đợi và đánh dấu đã thăm.
2. Lấy một đỉnh ra khỏi hàng đợi, khám phá tất cả các đỉnh kề chưa thăm của nó và đưa chúng vào hàng đợi.
3. Lặp lại quá trình cho đến khi hàng đợi rỗng.

**Code (Java):**
```java 
 
import java.util.*;

public class BFS { 
    public static void bfs(int start, List<List<Integer>> adj) { 
        boolean[] visited = new boolean[adj.size()]; 
        Queue<Integer> queue = new LinkedList<>(); 
         
        visited[start] = true; 
        queue.add(start); 
         
        while (!queue.isEmpty()) { 
            int node = queue.poll(); 
            System.out.print(node + " "); 
             
            for (int neighbor : adj.get(node)) { 
                if (!visited[neighbor]) { 
                    visited[neighbor] = true; 
                    queue.add(neighbor); 
                } 
            } 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 6; 
        List<List<Integer>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        }

        adj.get(0).add(1); 
        adj.get(0).add(2); 
        adj.get(1).add(0); 
        adj.get(1).add(3); 
        adj.get(2).add(0); 
        adj.get(2).add(3); 
        adj.get(3).add(1); 
        adj.get(3).add(2); 
        adj.get(3).add(4); 
        adj.get(4).add(3); 
        adj.get(4).add(5); 
        adj.get(5).add(4); 
 
        System.out.println("BFS traversal:"); 
        bfs(0, adj); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V + E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V)

**3. Thuật toán Dijkstra**

**Lý thuyết:**

Thuật toán Dijkstra được dùng để tìm đường đi ngắn nhất giữa các đỉnh trong đồ thị có trọng số cạnh không âm. Thuật toán dùng hàng đợi ưu tiên để khám phá đỉnh chưa thăm gần nhất.

**Thuật toán:**
1. Khởi tạo khoảng cách đến đỉnh nguồn bằng 0 và đến tất cả các đỉnh khác bằng vô cùng.
2. Dùng hàng đợi ưu tiên để chọn đỉnh chưa thăm có khoảng cách đã biết nhỏ nhất.
3. Với mỗi đỉnh kề chưa thăm, cập nhật khoảng cách ngắn nhất đã biết.
4. Lặp lại cho đến khi tất cả các đỉnh đều đã được thăm.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class Dijkstra { 
    public static void dijkstra(int src, int V, List<List<Node>> adj) { 
        int[] dist = new int[V]; 
        Arrays.fill(dist, Integer.MAX_VALUE); 
        dist[src] = 0; 
 
        PriorityQueue<Node> pq = new PriorityQueue<>(Comparator.comparingInt(node -> 
node.cost)); 
        pq.add(new Node(src, 0)); 
 
        while (!pq.isEmpty()) { 
            Node node = pq.poll(); 
            int u = node.vertex; 
 
            for (Node neighbor : adj.get(u)) { 
                int v = neighbor.vertex; 
                int weight = neighbor.cost; 
 
                if (dist[u] + weight < dist[v]) { 
                    dist[v] = dist[u] + weight; 
                    pq.add(new Node(v, dist[v])); 
                } 
            } 
        }

        System.out.println("Shortest distances from source:"); 
        for (int i = 0; i < V; i++) { 
            System.out.println("Node " + i + " distance: " + dist[i]); 
        } 
    } 
 
    static class Node { 
        int vertex; 
        int cost; 
 
        public Node(int vertex, int cost) { 
            this.vertex = vertex; 
            this.cost = cost; 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 5; 
        List<List<Node>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        } 
 
        adj.get(0).add(new Node(1, 9)); 
        adj.get(0).add(new Node(2, 6)); 
        adj.get(0).add(new Node(3, 5)); 
        adj.get(0).add(new Node(4, 3)); 
        adj.get(2).add(new Node(1, 2));

        adj.get(2).add(new Node(3, 4)); 
 
        dijkstra(0, V, adj); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O((V + E) log V), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V)

**4. Thuật toán Bellman-Ford**

**Lý thuyết:**

Thuật toán Bellman-Ford được dùng để tìm đường đi ngắn nhất từ một đỉnh nguồn đến tất cả các đỉnh khác trong đồ thị, kể cả khi có trọng số cạnh âm. Khác với Dijkstra, thuật toán này hoạt động được trên đồ thị có trọng số âm nhưng chậm hơn.

**Thuật toán:**
1. Khởi tạo khoảng cách đến đỉnh nguồn bằng 0 và đến tất cả các đỉnh khác bằng vô cùng.
2. Với mỗi cạnh, thử nới lỏng (relax) cạnh đó bằng cách cập nhật khoảng cách đến đỉnh đích của nó.
3. Lặp lại quá trình V-1 lần (với V là số đỉnh).
4. Kiểm tra chu trình trọng số âm bằng cách chạy quá trình nới lỏng thêm một lần nữa.

**Code (Java):**
```java 
 
import java.util.Arrays; 
 
public class BellmanFord { 
    public static void bellmanFord(int[][] edges, int V, int src) { 
        int[] dist = new int[V]; 
        Arrays.fill(dist, Integer.MAX_VALUE); 
        dist[src] = 0;

        for (int i = 0; i < V - 1; i++) { 
            for (int[] edge : edges) { 
                int u = edge[0]; 
                int v = edge[1]; 
                int weight = edge[2]; 
 
                if (dist[u] != Integer.MAX_VALUE && dist[u] + weight < dist[v]) { 
                    dist[v] = dist[u] + weight; 
                } 
            } 
        } 
 
        // Check for negative weight cycle 
        for (int[] edge : edges) { 
            int u = edge[0]; 
            int v = edge[1]; 
            int weight = edge[2]; 
            if (dist[u] != Integer.MAX_VALUE && dist[u] + weight < dist[v]) { 
                System.out.println("Graph contains negative weight cycle"); 
                return; 
            } 
        } 
 
        System.out.println("Shortest distances from source:"); 
        for (int i = 0; i < V; i++) { 
            System.out.println("Node " + i + " distance: " + dist[i]); 
        } 
    }

    public static void main(String[] args) { 
        int V = 5; 
        int[][] edges = { 
            {0, 1, -1}, 
            {0, 2, 4}, 
            {1, 2, 3}, 
            {1, 3, 2}, 
            {1, 4, 2}, 
            {3, 2, 5}, 
            {3, 1, 1}, 
            {4, 3, -3} 
        }; 
 
        bellmanFord(edges, V, 0); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V * E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V)

### Thuật toán Floyd-Warshall (Đường đi ngắn nhất giữa mọi cặp đỉnh)

**Lý thuyết:**

Thuật toán Floyd-Warshall được dùng để tìm đường đi ngắn nhất giữa mọi cặp đỉnh trong đồ thị, có thể có trọng số cạnh dương hoặc âm (nhưng không có chu trình trọng số âm). Thuật toán so sánh tất cả các đường đi có thể đi qua các đỉnh để tìm đường đi ngắn nhất giữa từng cặp.

**Thuật toán:**
1. Khởi tạo ma trận dist[][], trong đó dist[i][j] là khoảng cách trực tiếp giữa đỉnh i và đỉnh j.
2. Với mỗi đỉnh trung gian k, kiểm tra xem đường đi từ i đến j qua k có ngắn hơn đường đi hiện biết dist[i][j] không. Nếu có, cập nhật dist[i][j].
3. Sau khi xét hết tất cả các đỉnh làm trung gian, ma trận dist[][] sẽ chứa đường đi ngắn nhất giữa mọi cặp đỉnh.

**Code (Java):**
```java 
 
public class FloydWarshall { 
    static final int INF = 99999; // Use a large number to represent infinity 
 
    public static void floydWarshall(int[][] graph) { 
        int V = graph.length; 
        int[][] dist = new int[V][V]; 
 
        // Initialize the solution matrix as input graph matrix 
        for (int i = 0; i < V; i++) { 
            for (int j = 0; j < V; j++) { 
                dist[i][j] = graph[i][j]; 
            } 
        } 
 
        // Update the distance matrix using Floyd-Warshall Algorithm 
        for (int k = 0; k < V; k++) { 
            for (int i = 0; i < V; i++) { 
                for (int j = 0; j < V; j++) { 
                    if (dist[i][j] > dist[i][k] + dist[k][j]) { 
                        dist[i][j] = dist[i][k] + dist[k][j]; 
                    } 
                } 
            }
        }
        printSolution(dist); 
    }

    private static void printSolution(int[][] dist) { 
        int V = dist.length; 
        System.out.println("Shortest distances between every pair of vertices:"); 
        for (int i = 0; i < V; i++) { 
            for (int j = 0; j < V; j++) { 
                if (dist[i][j] == INF) { 
                    System.out.print("INF "); 
                } else { 
                    System.out.print(dist[i][j] + " "); 
                } 
            } 
            System.out.println(); 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 4; 
        int[][] graph = { 
            {0, 3, INF, 7}, 
            {8, 0, 2, INF}, 
            {5, INF, 0, 1}, 
            {2, INF, INF, 0} 
        };

        floydWarshall(graph); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V^3), với V là số đỉnh.
- Độ phức tạp không gian: O(V^2) cho ma trận khoảng cách.

### Thuật toán tìm kiếm A*

**Lý thuyết:**

Thuật toán tìm kiếm A* là một thuật toán tìm đường và duyệt đồ thị phổ biến, được dùng rộng rãi trong AI, đặc biệt là trong game. Nó kết hợp ưu điểm của thuật toán Dijkstra và tìm kiếm tham lam ưu tiên tốt nhất (Greedy Best-First Search) bằng cách dùng một hàm heuristic để định hướng tìm kiếm.

**Thuật toán:**
1. Danh sách mở (open list): các đỉnh cần được đánh giá.
2. Danh sách đóng (closed list): các đỉnh đã được đánh giá.
3. Với mỗi đỉnh, tính f(n) = g(n) + h(n):
    - g(n): Chi phí để đến được đỉnh đó.
    - h(n): Ước lượng heuristic của chi phí để đến đích (ví dụ: khoảng cách Euclid).
4. Ở mỗi bước, chọn đỉnh trong danh sách mở có giá trị f(n) nhỏ nhất và đánh giá nó.
5. Lặp lại cho đến khi đến đích.

**Code (Java):**
```java 
 
import java.util.*; 
 
class AStar { 
    static class Node implements Comparable<Node> { 
        int x, y; 
        int gCost, hCost, fCost;

        Node parent;
 
        Node(int x, int y) { 
            this.x = x; 
            this.y = y; 
        } 
 
        @Override 
        public int compareTo(Node o) { 
            return Integer.compare(this.fCost, o.fCost); 
        } 
    } 
 
    static int[][] directions = { {0, 1}, {1, 0}, {0, -1}, {-1, 0} }; 
 
    public static List<Node> aStarSearch(Node[][] grid, Node start, Node goal) { 
        PriorityQueue<Node> openList = new PriorityQueue<>(); 
        Set<Node> closedList = new HashSet<>(); 
 
        start.gCost = 0; 
        start.hCost = heuristic(start, goal); 
        start.fCost = start.gCost + start.hCost; 
        openList.add(start); 
 
        while (!openList.isEmpty()) { 
            Node current = openList.poll(); 
 
            if (current.equals(goal)) {
                return reconstructPath(current);
            } 
 
            closedList.add(current); 
 
            for (int[] direction : directions) { 
                int newX = current.x + direction[0]; 
                int newY = current.y + direction[1]; 
 
                if (isValid(grid, newX, newY)) { 
                    Node neighbor = grid[newX][newY]; 
 
                    if (closedList.contains(neighbor)) { 
                        continue; 
                    } 
 
                    int tentativeGCost = current.gCost + 1;  // Assuming uniform cost for moving 
                    if (tentativeGCost < neighbor.gCost || !openList.contains(neighbor)) { 
                        neighbor.gCost = tentativeGCost; 
                        neighbor.hCost = heuristic(neighbor, goal); 
                        neighbor.fCost = neighbor.gCost + neighbor.hCost; 
                        neighbor.parent = current; 
 
                        if (!openList.contains(neighbor)) { 
                            openList.add(neighbor); 
                        } 
                    } 
                } 
            } 
        }
        return null;  // No path found 
    } 
 
    private static List<Node> reconstructPath(Node current) { 
        List<Node> path = new ArrayList<>(); 
        while (current != null) { 
            path.add(current); 
            current = current.parent; 
        } 
        Collections.reverse(path); 
        return path; 
    } 
 
    private static boolean isValid(Node[][] grid, int x, int y) { 
        return x >= 0 && x < grid.length && y >= 0 && y < grid[0].length; 
    } 
 
    private static int heuristic(Node a, Node b) { 
        return Math.abs(a.x - b.x) + Math.abs(a.y - b.y);  // Manhattan Distance 
    } 
 
    public static void main(String[] args) { 
        int size = 5; 
        Node[][] grid = new Node[size][size]; 
        for (int i = 0; i < size; i++) { 
            for (int j = 0; j < size; j++) { 
                grid[i][j] = new Node(i, j); 
            } 
        }

        Node start = grid[0][0]; 
        Node goal = grid[4][4]; 
 
        List<Node> path = aStarSearch(grid, start, goal); 
        if (path != null) { 
            for (Node node : path) { 
                System.out.println("Path: (" + node.x + ", " + node.y + ")"); 
            } 
        } else { 
            System.out.println("No path found"); 
        } 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(b^d), với b là hệ số phân nhánh và d là độ sâu của lời giải.
- Độ phức tạp không gian: O(b^d) cho danh sách mở và danh sách đóng.

### Thuật toán Kruskal (Cây khung nhỏ nhất)

**Lý thuyết:**

Thuật toán Kruskal là một thuật toán tham lam dùng để tìm Cây khung nhỏ nhất (Minimum Spanning Tree – MST) của một đồ thị vô hướng liên thông. Thuật toán chọn các cạnh theo thứ tự trọng số tăng dần và thêm chúng vào MST nếu chúng không tạo thành chu trình.

**Thuật toán:**
1. Sắp xếp tất cả các cạnh theo thứ tự trọng số không giảm.
2. Chọn cạnh nhỏ nhất và kiểm tra xem nó có tạo chu trình với MST hiện có không. Nếu không, thêm nó vào MST.
3. Dùng Union-Find để phát hiện chu trình.
4. Lặp lại cho đến khi MST có đúng (V-1) cạnh, với V là số đỉnh.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class Kruskal { 
    static class Edge implements Comparable<Edge> { 
        int src, dest, weight; 
 
        public Edge(int src, int dest, int weight) { 
            this.src = src; 
            this.dest = dest; 
            this.weight = weight; 
        } 
 
        @Override 
        public int compareTo(Edge compareEdge) { 
            return this.weight - compareEdge.weight; 
        } 
    } 
 
    static class Subset { 
        int parent, rank; 
    } 
 
    int V, E; 
    Edge[] edges; 
 
    Kruskal(int V, int E) {
        this.V = V;
        this.E = E;
        edges = new Edge[E]; 
    } 
 
    int find(Subset[] subsets, int i) { 
        if (subsets[i].parent != i) { 
            subsets[i].parent = find(subsets, subsets[i].parent); 
        } 
        return subsets[i].parent; 
    } 
 
    void union(Subset[] subsets, int x, int y) { 
        int rootX = find(subsets, x); 
        int rootY = find(subsets, y); 
 
        if (subsets[rootX].rank < subsets[rootY].rank) { 
            subsets[rootX].parent = rootY; 
        } else if (subsets[rootX].rank > subsets[rootY].rank) { 
            subsets[rootY].parent = rootX; 
        } else { 
            subsets[rootY].parent = rootX; 
            subsets[rootX].rank++; 
        } 
    } 
 
    void kruskalMST() { 
        Edge[] result = new Edge[V]; 
        int e = 0; 
        int i = 0;

        for (i = 0; i < V; ++i) {
            result[i] = new Edge(0, 0, 0); 
        } 
 
        Arrays.sort(edges); 
 
        Subset[] subsets = new Subset[V]; 
        for (i = 0; i < V; ++i) { 
            subsets[i] = new Subset(); 
            subsets[i].parent = i; 
            subsets[i].rank = 0; 
        } 
 
        i = 0; 
        while (e < V - 1) { 
            Edge nextEdge = edges[i++]; 
            int x = find(subsets, nextEdge.src); 
            int y = find(subsets, nextEdge.dest); 
 
            if (x != y) { 
                result[e++] = nextEdge; 
                union(subsets, x, y); 
            } 
        } 
 
        System.out.println("Edges in the MST:"); 
        for (i = 0; i < e; ++i) { 
            System.out.println(result[i].src + " -- " + result[i].dest + " == " + result[i].weight); 
        }
    }
 
    public static void main(String[] args) { 
        int V = 4; 
        int E = 5; 
        Kruskal graph = new Kruskal(V, E); 
 
        graph.edges[0] = new Edge(0, 1, 10); 
        graph.edges[1] = new Edge(0, 2, 6); 
        graph.edges[2] = new Edge(0, 3, 5); 
        graph.edges[3] = new Edge(1, 3, 15); 
        graph.edges[4] = new Edge(2, 3, 4); 
 
        graph.kruskalMST(); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(E log E + V log V), với E là số cạnh và V là số đỉnh.
- Độ phức tạp không gian: O(V) cho cấu trúc union-find.

### Thuật toán Prim (Cây khung nhỏ nhất)

**Lý thuyết:**

Thuật toán Prim là một thuật toán tham lam tìm Cây khung nhỏ nhất (MST) của một đồ thị vô hướng có trọng số. Thuật toán bắt đầu từ một đỉnh và mở rộng MST bằng cách thêm cạnh nhỏ nhất nối một đỉnh trong MST với một đỉnh nằm ngoài MST.

**Thuật toán:**
1. Bắt đầu với một đỉnh bất kỳ làm MST ban đầu.
2. Ở mỗi bước, thêm cạnh nhỏ nhất nối một đỉnh trong MST với một đỉnh nằm ngoài MST.
3. Lặp lại cho đến khi tất cả các đỉnh đều nằm trong MST.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class PrimMST { 
    class Edge implements Comparable<Edge> { 
        int vertex, weight; 
 
        public Edge(int vertex, int weight) { 
            this.vertex = vertex; 
            this.weight = weight; 
        } 
 
        public int compareTo(Edge compareEdge) { 
            return this.weight - compareEdge.weight; 
        } 
    } 
 
    public void primMST(int[][] graph) { 
        int V = graph.length; 
        boolean[] inMST = new boolean[V]; 
        PriorityQueue<Edge> pq = new PriorityQueue<>(); 
        int[] key = new int[V]; 
        int[] parent = new int[V]; 
 
        Arrays.fill(key, Integer.MAX_VALUE); 
        key[0] = 0; 
        parent[0] = -1;

        pq.add(new Edge(0, key[0])); 
 
        while (!pq.isEmpty()) { 
            Edge node = pq.poll(); 
            int u = node.vertex; 
            inMST[u] = true; 
 
            for (int v = 0; v < V; v++) { 
                if (graph[u][v] != 0 && !inMST[v] && graph[u][v] < key[v]) { 
                    key[v] = graph[u][v]; 
                    pq.add(new Edge(v, key[v])); 
                    parent[v] = u; 
                } 
            } 
        } 
 
        printMST(parent, graph); 
    } 
 
    public void printMST(int[] parent, int[][] graph) { 
        System.out.println("Edge \tWeight"); 
        for (int i = 1; i < graph.length; i++) { 
            System.out.println(parent[i] + " - " + i + "\t" + graph[i][parent[i]]); 
        } 
    } 
 
    public static void main(String[] args) { 
        PrimMST prim = new PrimMST(); 
        int[][] graph = {
            {0, 2, 0, 6, 0}, 
            {2, 0, 3, 8, 5}, 
            {0, 3, 0, 0, 7}, 
            {6, 8, 0, 0, 9}, 
            {0, 5, 7, 9, 0} 
        }; 
        prim.primMST(graph); 
    } 
}
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V^2) với cách biểu diễn bằng ma trận kề.
- Độ phức tạp không gian: O(V) để lưu mảng key và parent.

### Thuật toán Tarjan (Thành phần liên thông mạnh)

**Lý thuyết:**

Thuật toán Tarjan được dùng để tìm các Thành phần liên thông mạnh (Strongly Connected Components – SCC) trong đồ thị có hướng. Thuật toán dùng tìm kiếm theo chiều sâu (DFS) và một ngăn xếp để theo dõi các đỉnh. Ý tưởng chính là dùng giá trị low-link để xác định một đỉnh có thuộc một thành phần liên thông mạnh hay không.

**Thuật toán:**
1. Thực hiện duyệt DFS, ghi lại thời điểm phát hiện (discovery time) của các đỉnh.
2. Dùng giá trị low-link để theo dõi thời điểm phát hiện nhỏ nhất có thể đến được từ đỉnh hiện tại.
3. Nếu thời điểm phát hiện của một đỉnh bằng giá trị low-link của nó, đỉnh đó là gốc của một SCC.
4. Tiếp tục quá trình này cho đến khi xử lý hết tất cả các đỉnh.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class TarjanSCC {

private int time = 0; 
    private int[] disc, low; 
    private boolean[] stackMember; 
    private Stack<Integer> stack; 
 
    public void SCCUtil(int u, List<List<Integer>> adj, int V) { 
        disc[u] = low[u] = ++time; 
        stack.push(u); 
        stackMember[u] = true; 
 
        for (int v : adj.get(u)) { 
            if (disc[v] == -1) { 
                SCCUtil(v, adj, V); 
                low[u] = Math.min(low[u], low[v]); 
            } else if (stackMember[v]) { 
                low[u] = Math.min(low[u], disc[v]); 
            } 
        } 
 
        int w = -1; 
        if (low[u] == disc[u]) { 
            while (w != u) { 
                w = stack.pop(); 
                System.out.print(w + " "); 
                stackMember[w] = false; 
            } 
            System.out.println(); 
        } 
    }

public void SCC(List<List<Integer>> adj, int V) { 
        disc = new int[V]; 
        low = new int[V]; 
        stackMember = new boolean[V]; 
        stack = new Stack<>(); 
 
        Arrays.fill(disc, -1); 
        Arrays.fill(low, -1); 
 
        for (int i = 0; i < V; i++) { 
            if (disc[i] == -1) { 
                SCCUtil(i, adj, V); 
            } 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 5; 
        List<List<Integer>> adj = new ArrayList<>(V); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        } 
 
        adj.get(0).add(2); 
        adj.get(2).add(1); 
        adj.get(1).add(0); 
        adj.get(0).add(3); 
        adj.get(3).add(4);

        TarjanSCC tarjan = new TarjanSCC(); 
        System.out.println("Strongly Connected Components in the graph:"); 
        tarjan.SCC(adj, V); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V + E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V) để lưu thời điểm phát hiện và giá trị low-link.

### Thuật toán Kosaraju (Thành phần liên thông mạnh)

**Lý thuyết:**

Thuật toán Kosaraju là một phương pháp khác để tìm các Thành phần liên thông mạnh (SCC) trong đồ thị có hướng. Thuật toán dựa trên hai lần tìm kiếm theo chiều sâu (DFS). Lần DFS thứ nhất dùng để sắp xếp các đỉnh theo thời điểm kết thúc, và lần DFS thứ hai dùng để khám phá các SCC trên đồ thị đảo ngược.

**Thuật toán:**
1. Thực hiện DFS trên đồ thị gốc, ghi lại thời điểm kết thúc của các đỉnh.
2. Đảo ngược đồ thị.
3. Thực hiện DFS trên đồ thị đảo ngược theo thứ tự thời điểm kết thúc giảm dần từ bước 1. Mỗi lần DFS sẽ tìm ra một thành phần liên thông mạnh.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class KosarajuSCC { 
    private void dfs(int v, boolean[] visited, List<List<Integer>> adj, Stack<Integer> stack) { 
        visited[v] = true; 
        for (int neighbor : adj.get(v)) { 
            if (!visited[neighbor]) {
                dfs(neighbor, visited, adj, stack); 
            } 
        } 
        stack.push(v); 
    } 
 
    private void reverseDfs(int v, boolean[] visited, List<List<Integer>> revAdj) { 
        visited[v] = true; 
        System.out.print(v + " "); 
        for (int neighbor : revAdj.get(v)) { 
            if (!visited[neighbor]) { 
                reverseDfs(neighbor, visited, revAdj); 
            } 
        } 
    } 
 
    public void kosaraju(List<List<Integer>> adj, int V) { 
        Stack<Integer> stack = new Stack<>(); 
        boolean[] visited = new boolean[V]; 
 
        for (int i = 0; i < V; i++) { 
            if (!visited[i]) { 
                dfs(i, visited, adj, stack); 
            } 
        } 
 
        List<List<Integer>> revAdj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            revAdj.add(new ArrayList<>());
        }
        
        for (int i = 0; i < V; i++) { 
            for (int neighbor : adj.get(i)) { 
                revAdj.get(neighbor).add(i); 
            } 
        } 
 
        Arrays.fill(visited, false); 
 
        while (!stack.isEmpty()) { 
            int v = stack.pop(); 
            if (!visited[v]) { 
                reverseDfs(v, visited, revAdj); 
                System.out.println(); 
            } 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 5; 
        List<List<Integer>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        } 
 
        adj.get(0).add(2); 
        adj.get(2).add(1); 
        adj.get(1).add(0); 
        adj.get(0).add(3);
        adj.get(3).add(4); 
 
        KosarajuSCC kosaraju = new KosarajuSCC(); 
        System.out.println("Strongly Connected Components in the graph:"); 
        kosaraju.kosaraju(adj, V); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V + E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V) cho mảng visited và ngăn xếp.

### Sắp xếp tô-pô (Topological Sorting)

**Lý thuyết:**

Sắp xếp tô-pô là một cách sắp thứ tự các đỉnh trong đồ thị có hướng không chu trình (DAG) sao cho với mọi cạnh có hướng u -> v, đỉnh u luôn đứng trước đỉnh v trong thứ tự đó.

**Thuật toán:**
1. Thực hiện DFS trên đồ thị và theo dõi thời điểm kết thúc của các đỉnh.
2. Khi DFS hoàn tất, đẩy các đỉnh vào ngăn xếp. Thứ tự tô-pô là thứ tự ngược với thứ tự kết thúc.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class TopologicalSort { 
    private void topologicalSortUtil(int v, boolean[] visited, Stack<Integer> stack, 
List<List<Integer>> adj) { 
        visited[v] = true; 
        for (int neighbor : adj.get(v)) { 
            if (!visited[neighbor]) {
                topologicalSortUtil(neighbor, visited, stack, adj); 
            } 
        } 
        stack.push(v); 
    } 
 
    public void topologicalSort(List<List<Integer>> adj, int V) { 
        Stack<Integer> stack = new Stack<>(); 
        boolean[] visited = new boolean[V]; 
 
        for (int i = 0; i < V; i++) { 
            if (!visited[i]) { 
                topologicalSortUtil(i, visited, stack, adj); 
            } 
        } 
 
        while (!stack.isEmpty()) { 
            System.out.print(stack.pop() + " "); 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 6; 
        List<List<Integer>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        } 
 
        adj.get(5).add(2);
        adj.get(5).add(0); 
        adj.get(4).add(0); 
        adj.get(4).add(1); 
        adj.get(2).add(3); 
        adj.get(3).add(1); 
 
        TopologicalSort topo = new TopologicalSort(); 
        System.out.println("Topological Sorting of the graph:"); 
        topo.topologicalSort(adj, V); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V + E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V) cho mảng visited và ngăn xếp.

### Union-Find (Disjoint Set Union – Hợp các tập rời nhau)

**Lý thuyết:**

Union-Find là một cấu trúc dữ liệu hỗ trợ hai thao tác: tìm tập chứa một phần tử cụ thể và hợp nhất hai tập. Nó hữu ích trong nhiều ứng dụng như phát hiện chu trình trong đồ thị và thuật toán Kruskal tìm Cây khung nhỏ nhất.

**Thuật toán:**
1. Find (Tìm): Xác định một phần tử cụ thể thuộc tập nào (dùng nén đường đi – path compression).
2. Union (Hợp): Gộp hai tập con thành một tập duy nhất (dùng hợp theo hạng – union by rank).

**Code (Java):**
```java 
 
public class UnionFind { 
    int[] parent, rank;

    public UnionFind(int n) { 
        parent = new int[n]; 
        rank = new int[n]; 
        for (int i = 0; i < n; i++) { 
            parent[i] = i; 
            rank[i] = 0; 
        } 
    } 
 
    public int find(int u) { 
        if (parent[u] != u) { 
            parent[u] = find(parent[u]); // Path compression 
        } 
        return parent[u]; 
    } 
 
    public void union(int u, int v) { 
        int rootU = find(u); 
        int rootV = find(v); 
        if (rootU != rootV) { 
            if (rank[rootU] < rank[rootV]) { 
                parent[rootU] = rootV; 
            } else if (rank[rootU] > rank[rootV]) { 
                parent[rootV] = rootU; 
            } else { 
                parent[rootV] = rootU; 
                rank[rootU]++; 
            } 
        }
    } 
 
    public static void main(String[] args) { 
        UnionFind uf = new UnionFind(5); 
 
        uf.union(0, 2); 
        uf.union(1, 3); 
        uf.union(1, 4); 
        System.out.println("Set of element 3: " + uf.find(3)); 
        System.out.println("Set of element 2: " + uf.find(2)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(α(n)) cho mỗi thao tác, với α là hàm Ackermann ngược, gần như là hằng số trong thực tế.
- Độ phức tạp không gian: O(n).

### Phát hiện chu trình (Đồ thị vô hướng và có hướng)

**Lý thuyết:**

Phát hiện chu trình xác định xem một đồ thị có chứa chu trình nào hay không. Trong đồ thị vô hướng, có thể phát hiện chu trình bằng DFS hoặc Union-Find. Trong đồ thị có hướng, có thể dùng DFS kèm một mảng "đã thăm" để theo dõi các lời gọi trong ngăn xếp đệ quy.

**Thuật toán cho đồ thị vô hướng (dùng DFS):**
1. Dùng DFS để khám phá từng đỉnh.
2. Nếu gặp một đỉnh đã được thăm và không phải là đỉnh cha của đỉnh hiện tại, ta đã tìm thấy một chu trình.

**Code (Đồ thị vô hướng – DFS, Java):**
```java 
 
import java.util.*;

public class CycleDetectionUndirected { 
    public boolean isCyclicUtil(int v, boolean[] visited, int parent, List<List<Integer>> adj) { 
        visited[v] = true; 
        for (int neighbor : adj.get(v)) { 
            if (!visited[neighbor]) { 
                if (isCyclicUtil(neighbor, visited, v, adj)) { 
                    return true; 
                } 
            } else if (neighbor != parent) { 
                return true; 
            } 
        } 
        return false; 
    } 
 
    public boolean isCyclic(List<List<Integer>> adj, int V) { 
        boolean[] visited = new boolean[V]; 
        for (int i = 0; i < V; i++) { 
            if (!visited[i]) { 
                if (isCyclicUtil(i, visited, -1, adj)) { 
                    return true; 
                } 
            } 
        } 
        return false; 
    } 
 
    public static void main(String[] args) { 
        int V = 5;
        List<List<Integer>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        } 
 
        adj.get(0).add(1); 
        adj.get(1).add(0); 
        adj.get(1).add(2); 
        adj.get(2).add(1); 
        adj.get(2).add(0); 
        adj.get(0).add(2); 
        adj.get(3).add(4); 
        adj.get(4).add(3); 
 
        CycleDetectionUndirected cd = new CycleDetectionUndirected(); 
        if (cd.isCyclic(adj, V)) { 
            System.out.println("Graph contains cycle"); 
        } else { 
            System.out.println("Graph does not contain cycle"); 
        } 
    } 
} 
```
**Độ phức tạp (Đồ thị vô hướng):**

- Độ phức tạp thời gian: O(V + E), với V là số đỉnh và E là số cạnh.
- Độ phức tạp không gian: O(V) cho mảng visited.

## <p align=center>Thuật toán tham lam</p>

**1. Bài toán chọn hoạt động (Activity Selection)**

**Lý thuyết:**

Bài toán chọn hoạt động yêu cầu chọn số lượng hoạt động lớn nhất sao cho chúng không chồng lấn nhau. Thuật toán tham lam được dùng để chọn các hoạt động dựa trên thời điểm kết thúc của chúng.

**Thuật toán:**
1. Sắp xếp các hoạt động theo thời điểm kết thúc.
2. Chọn hoạt động đầu tiên, sau đó lặp lại việc chọn hoạt động tiếp theo bắt đầu sau khi hoạt động được chọn gần nhất kết thúc.

**Code (Java):**
```java 
 
import java.util.Arrays; 
import java.util.Comparator; 
 
public class ActivitySelection { 
    public static void activitySelection(int[] start, int[] end) { 
        int n = start.length; 
        Integer[] indices = new Integer[n]; 
        for (int i = 0; i < n; i++) { indices[i] = i; }
 
        // Sort activities by end time 
        Arrays.sort(indices, Comparator.comparingInt(i -> end[i])); 
 
        System.out.println("Selected activities:"); 
        int lastEnd = -1; 
        for (int i : indices) { 
            if (start[i] >= lastEnd) {
                System.out.println("Activity: " + i + " (" + start[i] + ", " + end[i] + ")"); 
                lastEnd = end[i]; 
            } 
        } 
    } 
 
    public static void main(String[] args) { 
        int[] start = {1, 3, 0, 5, 8, 5}; 
        int[] end = {2, 4, 6, 7, 9, 9}; 
        activitySelection(start, end); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n log n), do bước sắp xếp.
- Độ phức tạp không gian: O(n)

**2. Thuật toán Kruskal (Cây khung nhỏ nhất)**

**Lý thuyết:**

Thuật toán Kruskal tìm Cây khung nhỏ nhất (MST) của một đồ thị bằng cách sắp xếp các cạnh theo thứ tự tăng dần và thêm lần lượt từng cạnh, đảm bảo không tạo thành chu trình.

**Thuật toán:**
1. Sắp xếp tất cả các cạnh theo trọng số.
2. Dùng cấu trúc dữ liệu union-find để thêm cạnh vào MST mà không tạo chu trình.
3. Tiếp tục cho đến khi MST có (V-1) cạnh.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class Kruskal {

static class Edge { 
        int src, dest, weight; 
 
        Edge(int src, int dest, int weight) { 
            this.src = src; 
            this.dest = dest; 
            this.weight = weight; 
        } 
    } 
 
    static class DisjointSet { 
        int[] parent, rank; 
 
        DisjointSet(int n) { 
            parent = new int[n]; 
            rank = new int[n]; 
            for (int i = 0; i < n; i++) { 
                parent[i] = i; 
                rank[i] = 0; 
            } 
        } 
 
        int find(int u) { 
            if (u != parent[u]) { 
                parent[u] = find(parent[u]); 
            } 
            return parent[u]; 
        }

        void union(int u, int v) { 
            int rootU = find(u); 
            int rootV = find(v); 
 
            if (rootU != rootV) { 
                if (rank[rootU] < rank[rootV]) { 
                    parent[rootU] = rootV; 
                } else if (rank[rootU] > rank[rootV]) { 
                    parent[rootV] = rootU; 
                } else { 
                    parent[rootV] = rootU; 
                    rank[rootU]++; 
                } 
            } 
        } 
    } 
 
    public static void kruskal(int V, List<Edge> edges) { 
        Collections.sort(edges, Comparator.comparingInt(e -> e.weight)); 
 
        DisjointSet ds = new DisjointSet(V); 
        List<Edge> mst = new ArrayList<>(); 
 
        for (Edge edge : edges) { 
            int u = edge.src; 
            int v = edge.dest; 
            if (ds.find(u) != ds.find(v)) { 
                ds.union(u, v); 
                mst.add(edge);
            }
        } 
 
        System.out.println("Edges in MST:"); 
        for (Edge edge : mst) { 
            System.out.println(edge.src + " - " + edge.dest + ": " + edge.weight); 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 4; 
        List<Edge> edges = Arrays.asList( 
            new Edge(0, 1, 10), 
            new Edge(0, 2, 6), 
            new Edge(0, 3, 5), 
            new Edge(1, 3, 15), 
            new Edge(2, 3, 4) 
        ); 
 
        kruskal(V, edges); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(E log E), do bước sắp xếp và các thao tác union-find.
- Độ phức tạp không gian: O(V + E)

**3. Thuật toán Prim (Cây khung nhỏ nhất)**

**Lý thuyết:**

Thuật toán Prim xây dựng Cây khung nhỏ nhất (MST) bằng cách bắt đầu từ một đỉnh và mở rộng cây bằng cách thêm cạnh ngắn nhất nối từ cây đến một đỉnh mới.

**Thuật toán:**
1. Bắt đầu từ một đỉnh bất kỳ.
2. Thêm cạnh nhỏ nhất nối cây với một đỉnh mới.
3. Lặp lại cho đến khi tất cả các đỉnh đều nằm trong MST.

**Code (Java):**
```java 
 
import java.util.*; 
 
public class Prim { 
    static class Edge { 
        int dest, weight; 
 
        Edge(int dest, int weight) { 
            this.dest = dest; 
            this.weight = weight; 
        } 
    } 
 
    public static void prim(int V, List<List<Edge>> adj) { 
        boolean[] inMST = new boolean[V]; 
        int[] key = new int[V]; 
        int[] parent = new int[V]; 
        PriorityQueue<Edge> pq = new PriorityQueue<>(Comparator.comparingInt(e -> 
e.weight)); 
 
        Arrays.fill(key, Integer.MAX_VALUE); 
        key[0] = 0; 
        pq.add(new Edge(0, 0)); 
        parent[0] = -1;

        while (!pq.isEmpty()) { 
            int u = pq.poll().dest; 
            inMST[u] = true; 
 
            for (Edge edge : adj.get(u)) { 
                int v = edge.dest; 
                int weight = edge.weight; 
 
                if (!inMST[v] && weight < key[v]) { 
                    key[v] = weight; 
                    pq.add(new Edge(v, key[v])); 
                    parent[v] = u; 
                } 
            } 
        } 
 
        System.out.println("Edges in MST:"); 
        for (int i = 1; i < V; i++) { 
            System.out.println(parent[i] + " - " + i + ": " + key[i]); 
        } 
    } 
 
    public static void main(String[] args) { 
        int V = 5; 
        List<List<Edge>> adj = new ArrayList<>(); 
        for (int i = 0; i < V; i++) { 
            adj.add(new ArrayList<>()); 
        }

        adj.get(0).add(new Edge(1, 2)); 
        adj.get(0).add(new Edge(3, 6)); 
        adj.get(1).add(new Edge(0, 2)); 
        adj.get(1).add(new Edge(2, 3)); 
        adj.get(1).add(new Edge(3, 8)); 
        adj.get(1).add(new Edge(4, 5)); 
        adj.get(2).add(new Edge(1, 3)); 
        adj.get(2).add(new Edge(4, 7)); 
        adj.get(3).add(new Edge(0, 6)); 
        adj.get(3).add(new Edge(1, 8)); 
        adj.get(3).add(new Edge(4, 9)); 
        adj.get(4).add(new Edge(1, 5)); 
        adj.get(4).add(new Edge(2, 7)); 
        adj.get(4).add(new Edge(3, 9)); 
 
        prim(V, adj); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(E log V), do các thao tác trên hàng đợi ưu tiên.
- Độ phức tạp không gian: O(V + E)

## <p align=center>Thuật toán quay lui</p>

**1. Bài toán N quân hậu (N-Queens)**

**Lý thuyết:**

Bài toán N quân hậu yêu cầu đặt N quân hậu lên bàn cờ N x N sao cho không có hai quân hậu nào ăn được nhau. Kỹ thuật quay lui giúp khám phá tất cả các cách đặt có thể.

**Thuật toán:**
1. Đặt lần lượt từng quân hậu vào các cột khác nhau.
2. Kiểm tra xem vị trí đặt hiện tại có an toàn không.
3. Nếu an toàn, đệ quy đặt quân hậu tiếp theo.
4. Quay lui nếu không thể đặt thêm quân hậu nào.

**Code (Java):**
```java 
 
public class NQueens { 
    public static void solveNQueens(int n) { 
        int[] board = new int[n]; 
        solve(board, 0, n); 
    } 
 
    private static void solve(int[] board, int row, int n) { 
        if (row == n) { 
            printBoard(board); 
            return; 
        } 
 
        for (int col = 0; col < n; col++) { 
            if (isSafe(board, row, col, n)) { 
                board[row] = col; 
                solve(board, row + 1, n); 
            } 
        } 
    } 
 
    private static boolean isSafe(int[] board, int row, int col, int n) {

    for (int i = 0; i < row; i++) { 
            if (board[i] == col || board[i] - i == col - row || board[i] + i == col + row) { 
                return false; 
            } 
        } 
        return true; 
    } 
 
    private static void printBoard(int[] board) { 
        int n = board.length; 
        for (int i = 0; i < n; i++) { 
            for (int j = 0; j < n; j++) { 
                if (board[i] == j) { 
                    System.out.print("Q "); 
                } else { 
                    System.out.print(". "); 
                } 
            } 
            System.out.println(); 
        } 
        System.out.println(); 
    } 
 
    public static void main(String[] args) { 
        int n = 4; 
        solveNQueens(n); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(N!), vì lời giải phải khám phá các hoán vị.
- Độ phức tạp không gian: O(N^2) để lưu bàn cờ.

**2. Giải Sudoku (Sudoku Solver)**

**Lý thuyết:**

Chương trình giải Sudoku điền vào lưới Sudoku 9x9 bằng kỹ thuật quay lui, đảm bảo mỗi số từ 1 đến 9 chỉ xuất hiện một lần trên mỗi hàng, mỗi cột và mỗi ô vuông con 3x3.

**Thuật toán:**
1. Tìm một ô trống.
2. Thử đặt các chữ số từ 1 đến 9.
3. Kiểm tra xem cách đặt có hợp lệ không.
4. Đệ quy giải ô tiếp theo.
5. Quay lui nếu cần.

**Code (Java):**
```java 
 
public class SudokuSolver { 
    public static void solveSudoku(int[][] board) { 
        solve(board); 
    } 
 
    private static boolean solve(int[][] board) { 
        for (int row = 0; row < 9; row++) { 
            for (int col = 0; col < 9; col++) { 
                if (board[row][col] == 0) { 
                    for (int num = 1; num <= 9; num++) { 
                        if (isValid(board, row, col, num)) { 
                            board[row][col] = num; 
                            if (solve(board)) { return true; }

                            board[row][col] = 0;  // Backtrack 
                        } 
                    } 
                    return false;  // No valid number found 
                } 
            } 
        } 
        return true;  // Sudoku solved 
    } 
 
    private static boolean isValid(int[][] board, int row, int col, int num) { 
        for (int i = 0; i < 9; i++) { 
            if (board[row][i] == num || board[i][col] == num || 
                board[row - row % 3 + i / 3][col - col % 3 + i % 3] == num) { 
                return false; 
            } 
        } 
        return true; 
    } 
 
    private static void printBoard(int[][] board) { 
        for (int[] row : board) { 
            for (int num : row) { 
                System.out.print(num + " "); 
            } 
            System.out.println(); 
        } 
    }

public static void main(String[] args) { 
        int[][] board = { 
            {5, 3, 0, 0, 7, 0, 0, 0, 0}, 
            {6, 0, 0, 1, 9, 5, 0, 0, 0}, 
            {0, 9, 8, 0, 0, 0, 0, 6, 0}, 
            {8, 0, 0, 0, 6, 0, 0, 0, 3}, 
            {4, 0, 0, 8, 0, 3, 0, 0, 1}, 
            {7, 0, 0, 0, 2, 0, 0, 0, 6}, 
            {0, 6, 0, 0, 0, 0, 2, 8, 0}, 
            {0, 0, 0, 4, 1, 9, 0, 0, 5}, 
            {0, 0, 0, 0, 8, 0, 0, 7, 9} 
        }; 
 
        solveSudoku(board); 
        printBoard(board); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(9^(N^2)), với N là kích thước lưới (9).
- Độ phức tạp không gian: O(1)

## <p align=center>Thuật toán thao tác bit</p>

**1. Đếm số bit 1 (Counting Set Bits)**

**Lý thuyết:**

Đếm số bit 1 là xác định số lượng bit có giá trị bằng 1 trong biểu diễn nhị phân của một số.

**Thuật toán:**
1. Duyệt qua từng bit của số.
2. Dùng phép AND bit với 1 để kiểm tra bit thấp nhất có bằng 1 không.
3. Dịch phải số đó và lặp lại cho đến khi số bằng 0.

**Code (Java):**
```java 
 
public class CountSetBits { 
    public static int countSetBits(int n) { 
        int count = 0; 
        while (n > 0) { 
            count += n & 1; 
            n >>= 1; 
        } 
        return count; 
    } 
 
    public static void main(String[] args) { 
        int n = 29;  // Binary: 11101 
        System.out.println("Number of set bits: " + countSetBits(n)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(log n), với log n là số bit của n.
- Độ phức tạp không gian: O(1)

**2. Tìm phần tử duy nhất không bị lặp**

**Lý thuyết:**

Cho một mảng trong đó mọi phần tử đều xuất hiện hai lần ngoại trừ một phần tử, hãy tìm phần tử không bị lặp đó bằng phép XOR bit.

**Thuật toán:**

1. Khởi tạo biến kết quả bằng 0.
2. XOR từng phần tử của mảng với biến kết quả.
3. Kết quả cuối cùng chính là phần tử không bị lặp.

**Code (Java):**
```java 
 
public class SingleNonDuplicate { 
    public static int findSingle(int[] nums) { 
        int result = 0; 
        for (int num : nums) { 
            result ^= num; 
        } 
        return result; 
    } 
 
    public static void main(String[] args) { 
        int[] nums = {1, 2, 3, 2, 1}; 
        System.out.println("The single element is: " + findSingle(nums)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n), với n là số phần tử.
- Độ phức tạp không gian: O(1)

## <p align=center>Thuật toán trên cây</p>

### Duyệt cây (In-order, Pre-order, Post-order)

**Lý thuyết:**

**Duyệt cây** là các phương pháp thăm tất cả các nút của một cây. Các cách duyệt phổ biến gồm:

1. **In-order – Trung thứ tự** (Trái, Gốc, Phải): Thăm cây con trái, sau đó đến gốc, rồi đến cây con phải.
2. **Pre-order – Tiền thứ tự** (Gốc, Trái, Phải): Thăm gốc trước, sau đó đến cây con trái, rồi đến cây con phải.
3. **Post-order – Hậu thứ tự** (Trái, Phải, Gốc): Thăm cây con trái, sau đó đến cây con phải, cuối cùng là gốc.

**Code (Java):**
```java 
 
class Node { 
    int data; 
    Node left, right; 
 
    public Node(int item) { 
        data = item; 
        left = right = null; 
    } 
} 
 
public class TreeTraversal { 
    Node root; 
 
    void inorder(Node node) { 
        if (node == null) return;

        inorder(node.left); 
        System.out.print(node.data + " "); 
        inorder(node.right); 
    }

    void preorder(Node node) { 
        if (node == null) return;

        System.out.print(node.data + " "); 
        preorder(node.left); 
        preorder(node.right); 
    } 
 
    void postorder(Node node) { 
        if (node == null) return;

        postorder(node.left); 
        postorder(node.right); 
        System.out.print(node.data + " "); 
    } 
 
    public static void main(String[] args) { 
        TreeTraversal tree = new TreeTraversal(); 
        tree.root = new Node(1); 
        tree.root.left = new Node(2); 
        tree.root.right = new Node(3); 
        tree.root.left.left = new Node(4); 
        tree.root.left.right = new Node(5); 
 
        System.out.println("Inorder traversal:"); 
        tree.inorder(tree.root); 
         
        System.out.println("\nPreorder traversal:"); 
        tree.preorder(tree.root);

        System.out.println("\nPostorder traversal:"); 
        tree.postorder(tree.root); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n), với n là số nút trong cây.
- Độ phức tạp không gian: O(h), với h là chiều cao của cây.

### Cây nhị phân tìm kiếm (BST): Chèn, Xóa, Tìm kiếm

**Lý thuyết:**

Cây nhị phân tìm kiếm (Binary Search Tree – BST) là một cây nhị phân trong đó mỗi nút có giá trị sao cho mọi giá trị trong cây con trái đều nhỏ hơn, và mọi giá trị trong cây con phải đều lớn hơn giá trị của chính nút đó.
- Chèn: Duyệt cây để tìm vị trí phù hợp và chèn nút mới vào.
- Tìm kiếm: Duyệt cây, so sánh giá trị cần tìm với nút hiện tại rồi đi sang trái hoặc sang phải.
- Xóa: Có ba trường hợp: nút cần xóa là nút lá, có một con, hoặc có hai con. Trường hợp phức tạp nhất là khi nút có hai con, khi đó ta tìm nút kế tiếp (successor) hoặc nút liền trước (predecessor) theo thứ tự trung thứ tự.

**Code (Java):**
```java 
 
class BST { 
    class Node { 
        int key; 
        Node left, right; 
 
        public Node(int item) { 
            key = item; 
            left = right = null;


---

<!-- PAGE_DONE: 94 -->
} 
    } 
 
    Node root; 
 
    BST() { 
        root = null; 
    } 
 
    // Insertion 
    void insert(int key) { 
        root = insertRec(root, key); 
    } 
 
    Node insertRec(Node root, int key) { 
        if (root == null) { 
            root = new Node(key); 
            return root; 
        } 
        if (key < root.key) 
            root.left = insertRec(root.left, key); 
        else if (key > root.key) 
            root.right = insertRec(root.right, key); 
 
        return root; 
    } 
 
    // Search 
    boolean search(int key) {


---

<!-- PAGE_DONE: 95 -->
return searchRec(root, key); 
    } 
 
    boolean searchRec(Node root, int key) { 
        if (root == null) 
            return false; 
        if (root.key == key) 
            return true; 
        if (root.key > key) 
            return searchRec(root.left, key); 
        return searchRec(root.right, key); 
    } 
 
    // Deletion 
    void delete(int key) { 
        root = deleteRec(root, key); 
    } 
 
    Node deleteRec(Node root, int key) { 
        if (root == null) 
            return root; 
 
        if (key < root.key) 
            root.left = deleteRec(root.left, key); 
        else if (key > root.key) 
            root.right = deleteRec(root.right, key); 
        else { 
            if (root.left == null) return root.right;
            else if (root.right == null) return root.left;
 
            root.key = minValue(root.right); 
            root.right = deleteRec(root.right, root.key); 
        } 
 
        return root; 
    } 
 
    int minValue(Node root) { 
        int minValue = root.key; 
        while (root.left != null) { 
            minValue = root.left.key; 
            root = root.left; 
        } 
        return minValue; 
    } 
 
    public static void main(String[] args) { 
        BST tree = new BST(); 
        tree.insert(50); 
        tree.insert(30); 
        tree.insert(20); 
        tree.insert(40); 
        tree.insert(70); 
        tree.insert(60); 
        tree.insert(80);
        
        System.out.println("Search 40: " + tree.search(40)); 
        tree.delete(40); 
        System.out.println("Search 40 after deletion: " + tree.search(40)); 
    } 
}
```
**Độ phức tạp thời gian:**

- Chèn: O(h), với h là chiều cao của cây.
- Tìm kiếm: O(h).
- Xóa: O(h).

### Tổ tiên chung thấp nhất (LCA)

**Lý thuyết:**

Tổ tiên chung thấp nhất (Lowest Common Ancestor – LCA) của hai nút p và q trong một cây là nút sâu nhất có cả p và q là hậu duệ. Có thể tìm LCA một cách hiệu quả bằng đệ quy.

**Thuật toán:**
1. Nếu nút hiện tại là p hoặc q, trả về nút đó.
2. Đệ quy tìm kiếm trong cây con trái và cây con phải.
3. Nếu cả hai bên trái và phải đều trả về khác null, nút hiện tại chính là LCA.

**Code (Java):**
```java 
 
class LCA { 
    static class Node { 
        int data; 
        Node left, right; 
 
        Node(int value) { 
            data = value; 
            left = right = null; 
        }
    }
 
    Node root; 
 
    Node findLCA(Node node, int n1, int n2) { 
        if (node == null) 
            return null; 
 
        if (node.data == n1 || node.data == n2) 
            return node; 
 
        Node left_lca = findLCA(node.left, n1, n2); 
        Node right_lca = findLCA(node.right, n1, n2); 
 
        if (left_lca != null && right_lca != null) 
            return node; 
 
        return (left_lca != null) ? left_lca : right_lca; 
    } 
 
    public static void main(String[] args) { 
        LCA tree = new LCA(); 
        tree.root = new Node(1); 
        tree.root.left = new Node(2); 
        tree.root.right = new Node(3); 
        tree.root.left.left = new Node(4); 
        tree.root.left.right = new Node(5); 
        tree.root.right.left = new Node(6); 
        tree.root.right.right = new Node(7);

        System.out.println("LCA(4, 5): " + tree.findLCA(tree.root, 4, 5).data); 
        System.out.println("LCA(4, 6): " + tree.findLCA(tree.root, 4, 6).data); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n), với n là số nút trong cây.
- Độ phức tạp không gian: O(h), với h là chiều cao của cây.

### Cây AVL (BST tự cân bằng)

**Lý thuyết:**

Cây AVL là một Cây nhị phân tìm kiếm tự cân bằng, trong đó chênh lệch chiều cao giữa cây con trái và cây con phải (gọi là hệ số cân bằng) tối đa là 1 tại mọi nút. Khi hệ số cân bằng lớn hơn 1 hoặc nhỏ hơn -1, các phép xoay sẽ được thực hiện để cân bằng lại cây.
- Chèn: Tương tự BST nhưng có thêm bước cập nhật chiều cao và cân bằng cây bằng các phép xoay (trái-phải, phải-trái).
- Xóa: Tương tự chèn, nhưng cũng cần cân bằng lại sau khi xóa.

**Code (Java):**
```java 
 
class AVLTree { 
    class Node { 
        int key, height; 
        Node left, right; 
 
        Node(int d) { 
            key = d; 
            height = 1; 
        } 
    }

    Node root; 
 
    int height(Node N) { 
        if (N == null) return 0; 

        return N.height; 
    } 
 
    int getBalance(Node N) { 
        if (N == null) 
            return 0; 
        return height(N.left) - height(N.right); 
    } 
 
    Node rightRotate(Node y) { 
        Node x = y.left; 
        Node T2 = x.right; 
        x.right = y; 
        y.left = T2; 
        y.height = Math.max(height(y.left), height(y.right)) + 1; 
        x.height = Math.max(height(x.left), height(x.right)) + 1; 
        return x; 
    } 
 
    Node leftRotate(Node x) { 
        Node y = x.right; 
        Node T2 = y.left; 
        y.left = x;

        x.right = T2; 
        x.height = Math.max(height(x.left), height(x.right)) + 1; 
        y.height = Math.max(height(y.left), height(y.right)) + 1; 
        return y; 
    } 
 
    Node insert(Node node, int key) { 
        if (node == null) return new Node(key); 
 
        if (key < node.key) 
            node.left = insert(node.left, key); 
        else if (key > node.key) 
            node.right = insert(node.right, key); 
        else return node; 
 
        node.height = 1 + Math.max(height(node.left), height(node.right)); 
 
        int balance = getBalance(node); 
 
        // Left Left Case 
        if (balance > 1 && key < node.left.key) 
            return rightRotate(node); 
 
        // Right Right Case 
        if (balance < -1 && key > node.right.key) 
            return leftRotate(node);

        // Left Right Case 
        if (balance > 1 && key > node.left.key) { 
            node.left = leftRotate(node.left); 
            return rightRotate(node); 
        } 
 
        // Right Left Case 
        if (balance < -1 && key < node.right.key) { 
            node.right = rightRotate(node.right); 
            return leftRotate(node); 
        } 
 
        return node; 
    } 
 
    void preOrder(Node node) { 
        if (node != null) { 
            System.out.print(node.key + " "); 
            preOrder(node.left); 
            preOrder(node.right); 
        } 
    } 
 
    public static void main(String[] args) { 
        AVLTree tree = new AVLTree(); 
        tree.root = tree.insert(tree.root, 10); 
        tree.root = tree.insert(tree.root, 20); 
        tree.root = tree.insert(tree.root, 30); 
        tree.root = tree.insert(tree.root, 40);

        tree.root = tree.insert(tree.root, 50); 
        tree.root = tree.insert(tree.root, 25); 
 
        System.out.println("Preorder traversal of the AVL tree is:"); 
        tree.preOrder(tree.root); 
    } 
} 
```
**Độ phức tạp:**

- Chèn: O(log n), với n là số nút.
- Phép xoay: O(1).
- Độ phức tạp không gian: O(log n) do ngăn xếp đệ quy.

## <p align=center>Thuật toán toán học</p>

### Thuật toán Euclid (ƯCLN)

**Lý thuyết:**

Thuật toán Euclid được dùng để tính Ước chung lớn nhất (ƯCLN – GCD) của hai số nguyên, tức là số nguyên lớn nhất chia hết cả hai số mà không để lại số dư. Thuật toán dựa trên tính chất GCD(a, b) = GCD(b, a % b).

**Thuật toán:**
1. Gọi a và b là hai số.
2. Trong khi b ≠ 0, đặt a = b và b = a % b.
3. Khi b bằng 0, a chính là ƯCLN.

**Code (Java):**
```java 
 
public class EuclideanAlgorithm { 
    public static int gcd(int a, int b) { 
        while (b != 0) { 
            int temp = b;
            b = a % b; 
            a = temp; 
        } 
        return a; 
    } 
 
    public static void main(String[] args) { 
        int a = 56, b = 98; 
        System.out.println("GCD of " + a + " and " + b + " is: " + gcd(a, b)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(log(min(a, b))).
- Độ phức tạp không gian: O(1).

### Sàng Eratosthenes (Số nguyên tố)

**Lý thuyết:**

Sàng Eratosthenes là một thuật toán hiệu quả để tìm tất cả các số nguyên tố không vượt quá một giới hạn n cho trước. Thuật toán đánh dấu các bội số của từng số nguyên tố, bắt đầu từ 2.

**Thuật toán:**
1. Tạo một mảng giá trị boolean, khởi tạo tất cả bằng true.
2. Bắt đầu với số nguyên tố đầu tiên là 2.
3. Đánh dấu tất cả các bội số của 2 là không phải số nguyên tố.
4. Chuyển sang số tiếp theo vẫn còn được đánh dấu là số nguyên tố và lặp lại quá trình với các bội số của nó.
5. Tiếp tục cho đến khi đã xử lý các số đến √n.

**Code (Java):**
```java 
 
public class SieveOfEratosthenes {

    public static void sieve(int n) {
        boolean[] isPrime = new boolean[n + 1]; 
        for (int i = 2; i <= n; i++) { 
            isPrime[i] = true; 
        } 
 
        for (int p = 2; p * p <= n; p++) { 
            if (isPrime[p]) { 
                for (int i = p * p; i <= n; i += p) { 
                    isPrime[i] = false; 
                } 
            } 
        } 
 
        for (int i = 2; i <= n; i++) { 
            if (isPrime[i]) { 
                System.out.print(i + " "); 
            } 
        } 
    } 
 
    public static void main(String[] args) { 
        int n = 50; 
        System.out.println("Prime numbers up to " + n + ":"); 
        sieve(n); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n log log n).
- Độ phức tạp không gian: O(n).

### Lũy thừa mô-đun (Modular Exponentiation)

**Lý thuyết:**

Lũy thừa mô-đun tính hiệu quả (base^exponent) % mod bằng kỹ thuật lũy thừa bằng cách bình phương (exponentiation by squaring). Phương pháp này hiệu quả với các số rất lớn.

**Thuật toán:**
1. Nếu exponent == 0, trả về 1.
2. Đệ quy tính base^(exponent/2) % mod rồi bình phương kết quả.
3. Nếu exponent là số lẻ, nhân thêm với base một lần nữa.

**Code (Java):**
```java 
 
public class ModularExponentiation { 
    public static long modExp(long base, long exp, long mod) { 
        if (exp == 0) return 1; 
        long half = modExp(base, exp / 2, mod); 
        half = (half * half) % mod; 
        if (exp % 2 != 0) { 
            half = (half * base) % mod; 
        } 
        return half; 
    } 
 
    public static void main(String[] args) { 
        long base = 2, exp = 10, mod = 1000000007; 
        System.out.println("Result: " + modExp(base, exp, mod)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(log exp).
- Độ phức tạp không gian: O(log exp) do đệ quy.


## <p align=center>Các thuật toán khác</p>

### 1. Thuật toán Floyd-Warshall (Đường đi ngắn nhất)

**Lý thuyết:**

Thuật toán Floyd-Warshall tìm đường đi ngắn nhất giữa mọi cặp đỉnh trong đồ thị có trọng số, xử lý được trọng số âm nhưng không được có chu trình trọng số âm.

**Thuật toán:**
1. Khởi tạo ma trận khoảng cách bằng trọng số các cạnh.
2. Với mỗi cặp đỉnh, kiểm tra xem một đỉnh trung gian có thể tạo ra đường đi ngắn hơn không.
3. Cập nhật ma trận khoảng cách tương ứng.

**Code (Java):**
```java 
 
public class FloydWarshall { 
    static final int INF = 99999; 
 
    public static void floydWarshall(int[][] graph) { 
        int V = graph.length; 
        int[][] dist = new int[V][V]; 
 
        for (int i = 0; i < V; i++) { 
            for (int j = 0; j < V; j++) { 
                dist[i][j] = graph[i][j]; 
            } 
        }
        for (int k = 0; k < V; k++) { 
            for (int i = 0; i < V; i++) { 
                for (int j = 0; j < V; j++) { 
                    if (dist[i][j] > dist[i][k] + dist[k][j]) { 
                        dist[i][j] = dist[i][k] + dist[k][j]; 
                    } 
                } 
            } 
        }
        printSolution(dist); 
    } 
 
    private static void printSolution(int[][] dist) { 
        int V = dist.length; 
        System.out.println("Shortest distances between every pair of vertices:"); 
        for (int i = 0; i < V; i++) { 
            for (int j = 0; j < V; j++) { 
                if (dist[i][j] == INF) { 
                    System.out.print("INF "); 
                } else { 
                    System.out.print(dist[i][j] + " "); 
                } 
            } 
            System.out.println(); 
        } 
    }
public static void main(String[] args) { 
        int V = 4; 
        int[][] graph = { 
            {0, 3, INF, 7}, 
            {8, 0, 2, INF}, 
            {5, INF, 0, 1}, 
            {2, INF, INF, 0} 
        }; 
 
        floydWarshall(graph); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(V^3), với V là số đỉnh.
- Độ phức tạp không gian: O(V^2)

### 2. Bài toán cái túi (0/1 Knapsack)

**Lý thuyết:**

Bài toán cái túi yêu cầu chọn các đồ vật với trọng lượng và giá trị cho trước để tối đa hóa tổng giá trị mà không vượt quá sức chứa trọng lượng. Bài toán này được giải bằng quy hoạch động.

**Thuật toán:**
1. Khởi tạo bảng DP, trong đó dp[i][w] biểu diễn giá trị lớn nhất có thể đạt được với i đồ vật đầu tiên và sức chứa w.
2. Điền bảng dựa trên việc chọn một đồ vật có cho giá trị cao hơn so với không chọn nó hay không.
3. Giá trị cuối cùng là giá trị lớn nhất có thể đạt được với sức chứa trọng lượng cho trước.

**Code (Java):**
```java

public class Knapsack { 
    public static int knapSack(int W, int[] weights, int[] values, int n) { 
        int[][] dp = new int[n + 1][W + 1]; 
        for (int i = 0; i <= n; i++) { 
            for (int w = 0; w <= W; w++) { 
                if (i == 0 || w == 0) { 
                    dp[i][w] = 0; 
                } else if (weights[i - 1] <= w) { 
                    dp[i][w] = Math.max(values[i - 1] + dp[i - 1][w - weights[i - 1]], dp[i - 1][w]); 
                } else { 
                    dp[i][w] = dp[i - 1][w]; 
                } 
            } 
        } 
        return dp[n][W]; 
    } 
    public static void main(String[] args) { 
        int[] values = {60, 100, 120}; 
        int[] weights = {10, 20, 30}; 
        int W = 50; 
        int n = values.length; 
        System.out.println("Maximum value in Knapsack = " + knapSack(W, weights, values, n)); 
    } 
} 
```
**Độ phức tạp:**

- Độ phức tạp thời gian: O(n * W), với n là số đồ vật và W là sức chứa trọng lượng tối đa.
- Độ phức tạp không gian: O(n * W)
