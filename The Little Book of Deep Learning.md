<!-- Trang 1 -->
The Little Book
of
Deep Learning
François Fleuret
UNIVERSITÉ
DE GENÈVE

---

<!-- Trang 2 -->
François Fleuret is a professor of computer science at the University of Geneva, Switzerland. 

The cover illustration is a schematic of the Neocognitron by Fukushima [1980], a key ancestor of deep neural networks. 

This ebook is formatted to fit on a phone screen.

---

<!-- Trang 3 -->
# _Contents_ 

|**Co**|**nten**|**ts**|**5**|
|---|---|---|---|
|**Li  i**|**st of i**|**figures**|**7**|
|**Fo**|**rewo**|**rd**|**8**|
|**I**|**Fou**|**ndations**|**10**|
|**1**|**Mac**|**hine Learning**|**11**|
||1.1|Learning from data . . . . . . .|12|
||1.2|Basis function regression . . . .|14|
||1.3|Under and overfitting . . . . . .|16|
||1.4|Categories of models . . . . . .|18|
|**2**|**Effi**|**ficient Computation**|**20**|
||2.1|GPUs, TPUs, and batches . . . .|21|
||2.2|Tensors . . . . . . . . . . . . . .|23|
|**3**|**Tra**|**ining**|**25**|
||3.1|Losses<br>. . . . . . . . . . . . . .|26|
||3.2|Autoregressive models . . . . .|30|
||3.3|Gradient descent<br>. . . . . . . .|35|



3

---

<!-- Trang 4 -->
||3.4|Backpropagation<br>. . . .|. . . .|40|
|---|---|---|---|---|
||3.5|The value of depth<br>. . .|. . . .|45|
||3.6|Training protocols<br>. . . <br>i|. . . .|48|
||3.7|The benefits of scale<br>. .|. . . .|52|
|**II**|**Dee**|**p Models**||**57**|
|**4**|**Mo**|**del Components**||**58**|
||4.1|The notion of layer . . .|. . . .|59|
||4.2|Linear layers . . . . . . .|. . . .|61|
||4.3|Activation functions<br>. .|. . . .|71|
||4.4|Pooling . . . . . . . . . .|. . . .|74|
||4.5|Dropout . . . . . . . . .|. . . .|77|
||4.6|Normalizing layers . . .|. . . .|80|
||4.7|Skip connections<br>. . . .|. . . .|84|
||4.8|Attention layers . . . . .|. . . .|87|
||4.9|Token embedding . . . .|. . . .|95|
||4.10|Positional encoding . . .|. . . .|96|
|**5**|**Arc**|**hitectures**||**98**|
||5.1|Multi-Layer Perceptrons|. . . .|99|
||5.2|Convolutional networks|. . . .|101|
||5.3|Attention models . . . .|. . . .|108|
|**III **|**Ap**|**plications**||**116**|
|**6**|**Pre**|**diction**||**117**|
||6.1|Image denoising . . . . .|. . . .|118|
||6.2|Image classification . . .|. . . .|120|
||6.3|Object detection . . . . .|. . . .|121|



4

---

<!-- Trang 5 -->
|6.4|Semantic segmentation|. . . .|.<br>126|
|---|---|---|---|
|6.5|Speech recognition . .|. . . .|.<br>129|
|6.6|Text-image representati|ons . .|.<br>131|
|6.7|Reinforcement learning|. . . .|.<br>134|
|**7**<br>**Syn**|**thesis**||**138**|
|7.1|Text generation . . . .|. . . .|.<br>139|
|7.2|Image generation . . .|. . . .|.<br>142|
|**8**<br>**The**|**Compute Schism**||**146**|
|8.1|Prompt Engineering<br>.|. . . .|.<br>147|
|8.2|Quantization . . . . . .|. . . .|.<br>150|
|8.3|Adapters . . . . . . . .|. . . .|.<br>153|
|8.4|Model merging<br>. . . .|. . . .|.<br>156|
|**The mi**|**ssing bits**||**158**|
|**Bibliog**|**raphy**||**164**|
|**Index**|||**176**|



5

---

<!-- Trang 6 -->
# _List of Figures_ 

|1.1|Kernel regression<br>. . .|. . . .|. .|.|14|
|---|---|---|---|---|---|
|1.2|Overfitting of kernel reg|i   ression|.|.|16|
|3.1|Causal autoregressive m|odel .|. .|.|32|
|3.2|Gradient descent . . . .|. . . .|. .|.|36|
|3.3|Backpropagation . . . .|. . . .|. .|.|40|
|3.4|Feature warping . . . .|. . . .|. .|.|46|
|3.5|Training and validation|losses|. .|.|49|
|3.6|Scaling laws<br>. . . . . .|. . . .|. .|.|53|
|3.7|Model training costs . .|. . . .|. .|.|55|
|4.1|1D convolution . . . . .|. . . .|. .|.|63|
|4.2|2D convolution . . . . .|. . . .|. .|.|64|
|4.3|Stride, padding, and dila|tion<br>.|. .|.|65|
|4.4|Receptive field . . . . .|. . . .|. .|.|68|
|4.5|Activation functions . .|. . . .|. .|.|72|
|4.6|Max pooling . . . . . .|. . . .|. .|.|75|
|4.7|Dropout . . . . . . . . .|. . . .|. .|.|78|
|4.8|Dropout 2D . . . . . . .|. . . .|. .|.|79|
|4.9|Batch normalization . .|. . . .|. .|.|81|
|4.10|Skip connections . . . .|. . . .|. .|.|85|



6

---

<!-- Trang 7 -->
|4.11|Attention operator interpretation|.|88|
|---|---|---|---|
|4.12|Complete attention operator . . .|.|90|
|4.13|Multi-Head Attention layer . . . .|.|92|
|5.1|Multi-Layer Perceptron . . . . . .|.|99|
|5.2|LeNet-like convolutional model<br>.|.|102|
|5.3|Residual block . . . . . . . . . . .|.|103|
|5.4|Downscaling residual block . . . .|.|104|
|5.5|ResNet-50 . . . . . . . . . . . . . .|.|105|
|5.6|Transformer components . . . . .|.|109|
|5.7|Transformer . . . . . . . . . . . .|.|110|
|5.8|GPT model . . . . . . . . . . . . .|.|112|
|5.9|ViT model<br>. . . . . . . . . . . . .|.|114|



|6.1|Convolutional object detector<br>.|.|.<br>122|
|---|---|---|---|
|6.2|Object detection with SSD<br>. . .|.|.<br>123|
|6.3|Semantic segmentation with PSP|.|.<br>127|
|6.4|CLIP zero-shot prediction . . . .|.|.<br>133|
|6.5|DQN state value evolution . . .|.|.<br>136|
|7.1|Few-shot prediction with a GPT|.|.<br>140|
|7.2|Denoising diffusion . . . . . . .|.|.<br>143|
|8.1|Chain-of-thought<br>. . . . . . . .|.|.<br>148|
|8.2|Quantization . . . . . . . . . . .|.|.<br>151|



7

---

<!-- Trang 8 -->
# _Foreword_ 

The current period of progress in artificial intelligence was triggered when Krizhevsky et al. [2012] demonstrated that an **<u>artifcial neural net</u>** - **<u>work</u>** designed twenty years earlier [LeCun et al., 1989] could outperform complex state-of-theart image recognition methods by a huge margin, simply by being a hundred times larger and trained on a dataset similarly scaled up. 

This breakthrough was made possible thanks to **<u>Graphical Processing Units</u>** <u>(</u> **<u>GPUs</u>** <u>), highly par-</u> allel consumer-grade computing devices developed for real-time image synthesis and repurposed for artificial neural networks. 

Since then, under the umbrella term of “ **<u>deep learning</u>** <u>,” innovations in the structures of these</u> networks, the strategies to train them, and dedicated hardware have allowed for an exponential increase in both their size and the quantity of training data they take advantage of [Sevilla 

8

---

<!-- Trang 9 -->
et al., 2022]. This has resulted in a wave of successful applications across technical domains, from computer vision and robotics to speech processing, and since 2020 in the development of Large Language Models with general protoreasoning capabilities [Chowdhery et al., 2022]. 

Although the bulk of deep learning is not difficult to understand, it combines diverse components such as linear algebra, calculus, probabilities, optimization, signal processing, programming, algorithmics, and high-performance computing, making it complicated to learn. 

Instead of trying to be exhaustive, this little book is limited to the background necessary to understand a few important models. This proved to be a popular approach, resulting in more than 500,000 downloads of the PDF file in the 12 months following its announcement on Twitter. 

If you did not get this book from its official URL https://fleuret.org/public/lbdl.pdf 

please do so, to allow the estimation of the number of readers. 

François Fleuret, May 19, 2024 

9

---

<!-- Trang 10 -->
PART I
FOUNDATIONS
10

---

<!-- Trang 11 -->
# _Chapter 1 Machine Learning_ 

**<u>Deep learning</u>** belongs historically to the larger field of statistical **<u>machine learning</u>** <u>, as it funda-</u> mentally concerns methods that are able to learn representations from data. The techniques involved come originally from **<u>artifcial neural net</u>** - **<u>works</u>** <u>, and the “deep” qualifier highlights that</u> models are long compositions of mappings, now known to achieve greater performance. 

The modularity, versatility, and scalability of deep models have resulted in a plethora of specific mathematical methods and software development tools, establishing deep learning as a distinct and vast technical field. 

11

---

<!-- Trang 12 -->
# _1.1 Learning from data_ 

The simplest use case for a model trained from data is when a signal _x_ is accessible, for instance, the picture of a license plate, from which one wants to predict a quantity _y_ , such as the string of characters written on the plate. 

In many real-world situations where _x_ is a highdimensional signal captured in an uncontrolled environment, it is too complicated to come up with an analytical recipe that relates _x_ and _y_ . 

What one can do is to collect a large **<u>training set</u>** 𝒟 of pairs ( _xn,yn_ ), and devise a **<u>paramet</u>** - **<u>ric model</u>** _f_ . This is a piece of computer code that incorporates **<u>trainable parameters</u>** _w_ that modulate its behavior, and such that, with the proper values _w_<sup>_∗_</sup> , it is a good predictor. “Good” here means that if an _x_ is given to this piece of code, the value _y_ ˆ = _f_ ( _x_ ; _w_<sup>_∗_</sup> ) it computes is a good estimate of the _y_ that would have been associated with _x_ in the training set had it been there. 

This notion of goodness is usually formalized with a **<u>loss</u>** ℒ ( _w_ ) which is small when _f_ ( _·_ ; _w_ ) is good on 𝒟 . Then, **<u>training</u>** the model consists of computing a value _w_<sup>_∗_</sup> that minimizes ℒ ( _w_<sup>_∗_</sup> ). 

12

---

<!-- Trang 13 -->
Most of the content of this book is about the definition of _f_ , which, in realistic scenarios, is a complex combination of pre-defined sub-modules. 

The trainable parameters that compose _w_ are often called **<u>weights</u>** <u>, by analogy with the synaptic</u> weights of biological neural networks. In addition to these parameters, models usually depend on **<u>hyper</u>** - **<u>parameters</u>** <u>,</u> which are set according to domain prior knowledge, best practices, or resource constraints. They may also be optimized in some way, but with techniques different from those used to optimize _w_ . 

13

---

<!-- Trang 14 -->
# _1.2 Basis function regression_ 

We can illustrate the training of a model in a simple case where _xn_ and _yn_ are two real numbers, the loss is the **<u>mean squared error</u>** <u>:</u> 



<!-- Start of picture text -->
N<br>ℒ ( w ) = N 1 �( yn − f ( xn ; w )) 2 , (1.1)<br>n =1<br><!-- End of picture text -->

and _f_ ( _·_ ; _w_ ) is a linear combination of a predefined basis of functions _f_ 1 _,...,fK_ , with _w_ = ( _w_ 1 _,...,wK_ ): 



<!-- Start of picture text -->
K<br>f ( x ; w ) = � wkfk ( x ) .<br>k =1<br><!-- End of picture text -->

Since _f_ ( _xn_ ; _w_ ) is linear with respect to the _wk_ s and ℒ ( _w_ ) is quadratic with respect to _f_ ( _xn_ ; _w_ ), 



Figure 1.1: _Given a basis of functions (blue curves) and a training set (black dots), we can compute an optimal linear combination of the former (red curve) to approximate the latter for the mean squared error._ 

14

---

<!-- Trang 15 -->
the loss ℒ ( _w_ ) is quadratic with respect to the _wk_ s, and finding _w_<sup>_∗_</sup> that minimizes it boils down to solving a linear system. See Figure 1.1 for an example with Gaussian kernels as _fk_ . 

15

---

<!-- Trang 16 -->
# _1.3 Under and overfitting_ 

A key element is the interplay between the **<u>ca</u>** - **<u>pacity</u>** of the model, that is its flexibility and ability to fit diverse data, and the amount and quality of the training data. When the capacity is insufficient, the model cannot fit the data, resulting in a high error during training. This is referred to as **<u>underf</u>** i **<u>tting</u>** <u>.</u> 

On the contrary, when the amount of data is insufficient, as illustrated in Figure 1.2, the model will often learn characteristics specific to the training examples, resulting in excellent performance during training, at the cost of a worse 



Figure 1.2: _If the amount of training data (black dots) is small compared to the capacity of the model, the empirical performance of the fitted model during training (red curve) reflects poorly its actual fit to the underlying data structure (thin black curve), and consequently its usefulness for prediction._ 

16

---

<!-- Trang 17 -->
fit to the global structure of the data, and poor performance on new inputs. This phenomenon is referred to as **<u>overf</u>** i **<u>tting</u>** <u>.</u> 

So, a large part of the art of applied **<u>machine learning</u>** is to design models that are not too flexible yet still able to fit the data. This is done by crafting the right **<u>inductive bias</u>** in a model, which means that its structure corresponds to the underlying structure of the data at hand. 

Even though this classical perspective is relevant for reasonably-sized deep models, things get confusing with large ones that have a very large number of trainable parameters and extreme capacity yet still perform well on prediction. We will come back to this in § 3.6 and § 3.7. 

17

---

<!-- Trang 18 -->
# _1.4 Categories of models_ 

We can organize the use of **<u>machine learning</u>** models into three broad categories: 

• **<u>Regression</u>** consists of predicting a continuous-valued vector _y ∈_ R<sup>_K_</sup> , for instance, a geometrical position of an object, given an input signal _X_ . This is a multi-dimensional generalization of the setup we saw in § 1.2. The training set is composed of pairs of an input signal and a **<u>ground</u>** - **<u>truth</u>** value. 

• **<u>Classifcation</u>** aims at predicting a value from a finite set _{_ 1 _,...,C}_ , for instance, the label _Y_ of an image _X_ . As with regression, the training set is composed of pairs of input signal, and groundtruth quantity, here a label from that set. The standard way of tackling this is to predict one score per potential class, such that the correct class has the maximum score. 

• **<u>Density modeling</u>** has as its objective to model the probability density function of the data _µX_ itself, for instance, images. In that case, the training set is composed of values _xn_ without associated quantities to predict, and the trained model should allow for the evaluation of the probability density function, or sampling from the distribution, or both. 

18

---

<!-- Trang 19 -->
Both regression and classification are generally referred to as **<u>supervised learning</u>** <u>, since the</u> value to be predicted, which is required as a target during training, has to be provided, for instance, by human experts. On the contrary, density modeling is usually seen as **<u>unsupervised learning</u>** <u>,</u> since it is sufficient to take existing data without the need for producing an associated ground-truth. 

These three categories are not disjoint; for instance, classification can be cast as class-score regression, or discrete sequence density modeling as iterated classification. Furthermore, they do not cover all cases. One may want to predict compounded quantities, or multiple classes, or model a density conditional on a signal. 

19

---

<!-- Trang 20 -->
# _Chapter 2 Efficient Computation_ 

From an implementation standpoint, deep learning is about executing heavy computations with large amounts of data. The **<u>Graphical Processing Units</u>** <u>(</u> **<u>GPUs</u>** <u>) have been instrumental in the suc-</u> cess of the field by allowing such computations to be run on affordable hardware. 

The importance of their use, and the resulting technical constraints on the computations that can be done efficiently, force the research in the field to constantly balance mathematical soundness and implementability of novel methods. 

20

---

<!-- Trang 21 -->
# _2.1 GPUs, TPUs, and batches_ 

Graphical Processing Units were originally designed for real-time image synthesis, which requires highly parallel architectures that happen to be well suited for deep models. As their usage for AI has increased, GPUs have been equipped with dedicated **<u>tensor cores</u>** <u>, and deep-learning</u> specialized chips such as Google’s **<u>Tensor Pro</u>** - **<u>cessing Units</u>** <u>(</u> **<u>TPUs</u>** <u>) have been developed.</u> 

A GPU possesses several thousand parallel units and its own fast memory. The limiting factor is usually not the number of computing units, but the **<u>read</u>** - **<u>write operations to memory</u>** <u>.</u> The slowest link is between the CPU memory and the GPU memory, and consequently one should avoid copying data across devices. Moreover, the structure of the GPU itself involves multiple levels of **<u>cache memory</u>** <u>, which are smaller but</u> faster, and computation should be organized to avoid copies between these different caches. 

This is achieved, in particular, by organizing the computation in **<u>batches of samples</u>** that can fit entirely in the GPU memory and are processed in parallel. When an operator combines a sample and model parameters, both have to be moved to the cache memory near the actual computing 

21

---

<!-- Trang 22 -->
units. Proceeding by batches allows for copying the model parameters only once, instead of doing it for each sample. In practice, a GPU processes a batch that fits in memory almost as quickly as it would process a single sample. 

A standard GPU has a theoretical **<u>peak perfor</u>** - **<u>mance</u>** of 10<sup>13</sup> –10<sup>14</sup> floating-point operations <u>(</u> **<u>FLOPs</u>** <u>)</u> per second, and its memory typically ranges from 8 to 80 gigabytes. The standard **<u>FP32</u>** encoding of float numbers is on 32 bits, but empirical results show that using encoding on 16 bits, or even less for some operands, does not degrade performance. 

We will come back in § 3.7 to the large size of deep architectures. 

22

---

<!-- Trang 23 -->
# _2.2 Tensors_ 

GPUs and **<u>deep learning frameworks</u>** such as PyTorch or JAX manipulate the quantities to be processed by organizing them as **<u>tensors</u>** <u>, which</u> are series of scalars arranged along several discrete axes. They are elements of R<sup>_N_1</sup><sup>_×···×ND_</sup> that generalize the notion of vector and matrix. 

Tensors are used to represent both the signals to be processed, the **<u>trainable parameters</u>** of the models, and the intermediate quantities they compute. The latter are called **<u>activations</u>** <u>,</u> in reference to neuronal activations. 

For instance, a time series is naturally encoded as a _T × D_ tensor, or, for historical reasons, as a _D × T_ tensor, where _T_ is its duration and _D_ is the dimension of the feature representation at every time step, often referred to as the number of **<u>channels</u>** <u>. Similarly, a 2D-structured signal can</u> be represented as a _D × H × W_ tensor, where _H_ and _W_ are its height and width. An RGB image would correspond to _D_ = 3, but the number of channels can grow up to several thousands in large models. 

Adding more dimensions allows for the representation of series of objects. For example, fifty RGB images of resolution 32 _×_ 24 can be encoded as 

23

---

<!-- Trang 24 -->
a 50 _×_ 3 _×_ 24 _×_ 32 tensor. 

Deep learning libraries provide a large number of operations that encompass standard linear algebra, complex reshaping and extraction, and deep-learning specific operations, some of which we will see in Chapter 4. The implementation of tensors separates the shape representation from the storage layout of the coefficients in memory, which allows many reshaping, transposing, and extraction operations to be done without coefficient copying, hence extremely rapidly. 

In practice, virtually any computation can be decomposed into elementary tensor operations, which avoids non-parallel loops at the language level and poor memory management. 

Besides being convenient tools, tensors are instrumental in achieving computational efficiency. All the people involved in the development of an operational deep model, from the designers of the drivers, libraries, and models to those of the computers and chips, know that the data will be manipulated as tensors. The resulting constraints on locality and block decomposability enable all the actors in this chain to come up with optimal designs. 

24

---

<!-- Trang 25 -->
# _Chapter 3 Training_ 

As introduced in § 1.1, training a model consists of minimizing a loss ℒ ( _w_ ) which reflects the performance of the predictor _f_ ( _·_ ; _w_ ) on a **<u>train</u>** - **<u>ing set</u>** 𝒟 . 

Since models are usually extremely complex, and their performance is directly related to how well the loss is minimized, this minimization is a key challenge, which involves both computational and mathematical difficulties. 

25

---

<!-- Trang 26 -->
# _3.1 Losses_ 

The example of the **<u>mean squared error</u>** from Equation 1.1 is a standard loss for predicting a continuous value. 

For density modeling, the standard loss is the likelihood of the data. If _f_ ( _x_ ; _w_ ) is to be interpreted as a normalized log-probability or logdensity, the loss is the opposite of the sum of its values over training samples, which corresponds to the likelihood of the data-set. 

## _Cross-entropy_ 

For **<u>classifcation</u>** <u>, the usual strategy is that the</u> output of the model is a vector with one component _f_ ( _x_ ; _w_ ) _y_ per class _y_ , interpreted as the logarithm of a non-normalized probability, or **<u>logit</u>** <u>.</u> 

With _X_ the input signal and _Y_ the class to predict, we can then compute from _f_ an estimate of the **<u>posterior probabilities</u>** <u>:</u> 



<!-- Start of picture text -->
exp f ( x ; w ) y<br>P ˆ( Y =  y | X  =  x ) = .<br>� z exp f ( x ; w ) z<br><!-- End of picture text -->

This expression is generally called the **<u>softmax</u>** <u>,</u> or more adequately, the **<u>softargmax</u>** <u>, of the logits.</u> 

26

---

<!-- Trang 27 -->
To be consistent with this interpretation, the model should be trained to maximize the probability of the true classes, hence to minimize the **<u>cross</u>** - **<u>entropy</u>** <u>, expressed as:</u> 



<!-- Start of picture text -->
N<br>ℒce( w ) =  − N 1 � log P ˆ ( Y =  yn | X  =  xn )<br>n =1<br>N<br>= N 1 n �=1 � − log � ex z pexp �� f ( xfn ( x ; wn ;) wyn ) z � .<br>L ce( f ( xn ; w ) ,yn )<br><!-- End of picture text -->

# _Contrastive loss_ 

In certain setups, even though the value to be predicted is continuous, the supervision takes the form of ranking constraints. The typical domain where this is the case is **<u>metric learning</u>** <u>,</u> where the objective is to learn a measure of distance between samples such that a sample _xa_ from a certain semantic class is closer to any sample _xb_ of the same class than to any sample _xc_ from another class. For instance, _xa_ and _xb_ can be two pictures of a certain person, and _xc_ a picture of someone else. 

The standard approach for such cases is to minimize a **<u>contrastive loss</u>** <u>,</u> in that case, for instance, the sum over triplets ( _xa,xb,xc_ ), such 

27

---

<!-- Trang 28 -->
that _ya_ = _yb̸_ = _yc_ , of 

max(0 _,_ 1 _− f_ ( _xa,xc_ ; _w_ )+ _f_ ( _xa,xb_ ; _w_ )) _._ 

This quantity will be strictly positive unless _f_ ( _xa,xc_ ; _w_ ) _≥_ 1+ _f_ ( _xa,xb_ ; _w_ ). 

# _Engineering the loss_ 

Usually, the loss minimized during training is not the actual quantity one wants to optimize ultimately, but a proxy for which finding the best model parameters is easier. For instance, crossentropy is the standard loss for classification, even though the actual performance measure is a classification error rate, because the latter has no informative gradient, a key requirement as we will see in § 3.3. 

It is also possible to add terms to the loss that depend on the trainable parameters of the model themselves to favor certain configurations. 

The **<u>weight decay</u>** regularization, for instance, consists of adding to the loss a term proportional to the sum of the squared parameters. This can be interpreted as having a Gaussian Bayesian prior on the parameters, which favors smaller values and thereby reduces the influence of the data. This degrades performance on the train- 

28

---

<!-- Trang 29 -->
ing set, but reduces the gap between the performance in training and that on new, unseen data. 

29

---

<!-- Trang 30 -->
# _3.2 Autoregressive models_ 

A key class of methods, particularly for dealing with discrete sequences in natural language processing and computer vision, are the **<u>autore</u>** - **<u>gressive models</u>** <u>,</u> 

## _The chain rule for probabilities_ 

Such models put to use the **<u>chain rule</u>** from probability theory: 



<!-- Start of picture text -->
P ( X 1 =  x 1 ,X 2 =  x 2 ,...,XT =  xT  ) =<br>P ( X 1 =  x 1)<br>× P ( X 2 =  x 2  | X 1 =  x 1)<br><!-- End of picture text -->



<!-- Start of picture text -->
× P ( XT =  xT | X 1 =  x 1 ,...,XT − 1 =  xT − 1) .<br><!-- End of picture text -->

Although this decomposition is valid for a random sequence of any type, it is particularly efficient when the signal of interest is a sequence of **<u>tokens</u>** from a finite **<u>vocabulary</u>** _{_ 1 _,...K}_ . 

With the convention that the additional token _∅_ stands for an “unknown” quantity, we can represent the event _{X_ 1 = _x_ 1 _,...,Xt_ = _xt}_ as the vector ( _x_ 1 _,...,xt,∅,...,∅_ ). 

30

---

<!-- Trang 31 -->
Then, a model 



<!-- Start of picture text -->
f :  {∅, 1 ,...,K} T → R K<br><!-- End of picture text -->

which, given such an input, computes a vector _lt_ of _K_ **<u>logits</u>** corresponding to 



<!-- Start of picture text -->
P ˆ( Xt | X 1 =  x 1 ,...,Xt− 1 =  xt− 1) ,<br><!-- End of picture text -->

allows to sample one token given the previous ones. 

The chain rule ensures that by sampling _T_ tokens _xt_ , one at a time given the previously sampled _x_ 1 _,...,xt−_ 1, we get a sequence that follows the joint distribution. This is an **<u>autoregressive</u>** generative model. 

Training such a model can be done by minimizing the sum across training sequences and time steps of the **<u>cross</u>** - **<u>entropy loss</u>** 



<!-- Start of picture text -->
L ce� f ( x 1 ,...,xt− 1 ,∅,...,∅ ; w ) ,xt � ,<br><!-- End of picture text -->

which is formally equivalent to maximizing the likelihood of the true _xt_ s. 

The value that is classically monitored is not the cross-entropy itself, but the **<u>perplexity</u>** <u>, which is</u> defined as the exponential of the cross-entropy. It corresponds to the number of values of a uniform distribution with the same entropy, which is generally more interpretable. 

31

---

<!-- Trang 32 -->
<!-- Start of picture text -->
l 1 l 2 l 3 ... lT − 1 lT<br>f<br>x 1 x 2 ... xT − 2 xT − 1<br><!-- End of picture text -->

Figure 3.1: _An autoregressive model f , is_ **_<u>causal</u>_** _if a time step xt of the input sequence modulates the predicted logits ls only if s > t, as depicted by the blue arrows. This allows computing the distributions at all the time steps in one pass during training. During sampling, however, the lt and xt are computed sequentially, the latter sampled with the former, as depicted by the red arrows._ 

# _Causal models_ 

The training procedure we just described requires a different input for each _t_ , and the bulk of the computation done for _t < t_<sup>_′_</sup> is repeated for _t_<sup>_′_</sup> . This is extremely inefficient since _T_ is often of the order of hundreds or thousands. 

The standard strategy to address this issue is to design a model _f_ that predicts all the vectors of logits _l_ 1 _,...,lT_ at once, that is: 



<!-- Start of picture text -->
f :  { 1 ,...,K} T → R T ×K ,<br><!-- End of picture text -->

32

---

<!-- Trang 33 -->
but with a computational structure such that the computed logits _lt_ for _xt_ depend only on the input values _x_ 1 _,...,xt−_ 1. 

Such a model is called **<u>causal</u>** <u>,</u> since it corresponds, in the case of temporal series, to not letting the future influence the past, as illustrated in Figure 3.1. 

The consequence is that the output at every position is the one that would be obtained if the input were only available up to before that position. During training, it allows one to compute the output for a full sequence and to maximize the predicted probabilities of all the tokens of that same sequence, which again boils down to minimizing the sum of the per-token cross-entropy. 

Note that, for the sake of simplicity, we have defined _f_ as operating on sequences of a fixed length _T_ . However, models used in practice, such as the transformers we will see in § 5.3, are able to process sequences of arbitrary length. 

# _Tokenizer_ 

One important technical detail when dealing with natural languages is that the representation as tokens can be done in multiple ways, ranging from the finest granularity of individual symbols 

33

---

<!-- Trang 34 -->
to entire words. The conversion to and from the token representation is carried out by a separate algorithm called a **<u>tokenizer</u>** <u>.</u> 

A standard method is the **<u>Byte Pair Encoding</u>** <u>(</u> **<u>BPE</u>** <u>) [Sennrich et al., 2015] that constructs to-</u> kens by hierarchically merging groups of characters, trying to get tokens that represent fragments of words of various lengths but of similar frequencies, allocating tokens to long frequent fragments as well as to rare individual symbols. 

34

---

<!-- Trang 35 -->
# _3.3 Gradient descent_ 

Except in specific cases like the linear regression we saw in § 1.2, the optimal parameters _w_<sup>_∗_</sup> do not have a closed-form expression. In the general case, the tool of choice to minimize a function is **<u>gradient descent</u>** <u>. It starts by initializing the pa-</u> rameters with a random _w_ 0, and then improves this estimate by iterating **<u>gradient steps</u>** <u>,</u> each consisting of computing the gradient of the loss with respect to the parameters, and subtracting a fraction of it: 



<!-- Start of picture text -->
wn +1 =  wn − η∇ ℒ |w ( wn ) . (3.1)<br><!-- End of picture text -->

This procedure corresponds to moving the current estimate a bit in the direction that locally decreases ℒ ( _w_ ) maximally, as illustrated in Figure 3.2. 

## _Learning rate_ 

The **<u>hyper</u>** - **<u>parameter</u>** _η_ is called the **<u>learning rate</u>** <u>.</u> It is a positive value that modulates how quickly the minimization is done, and must be chosen carefully. 

If it is too small, the optimization will be slow at best, and may be trapped in a **<u>local minimum</u>** early. If it is too large, the optimization may 

35

---

<!-- Trang 36 -->
_w_ 



<!-- Start of picture text -->
ℒ ( w )<br>w<br><!-- End of picture text -->

Figure 3.2: _At every point w, the gradient ∇_ ℒ _|w_ ( _w_ ) _is in the direction that maximizes the increase of_ ℒ _, orthogonal to the level curves (top). The gradient descent minimizes_ ℒ ( _w_ ) _iteratively by subtracting a fraction of the gradient at every step, resulting in a trajectory that follows the steepest descent (bottom)._ 

36

---

<!-- Trang 37 -->
bounce around a good minimum and never descend into it. As we will see in § 3.6, it can depend on the iteration number _n_ . 

# _Stochastic Gradient Descent_ 

All the losses used in practice can be expressed as an average of a loss per small group of samples, or per sample such as: 



<!-- Start of picture text -->
N<br>ℒ ( w ) = N 1 �𝓁 n ( w ) ,<br>n =1<br><!-- End of picture text -->

where 𝓁 _n_ ( _w_ ) = _L_ ( _f_ ( _xn_ ; _w_ ) _,yn_ ) for some _L_ , and the gradient is then: 



<!-- Start of picture text -->
N<br>∇ ℒ |w ( w ) = N 1 � ∇ 𝓁 n|w ( w ) . (3.2)<br>n =1<br><!-- End of picture text -->

The resulting **<u>gradient descent</u>** would compute exactly the sum in Equation 3.2, which is usually computationally heavy, and then update the parameters according to Equation 3.1. However, under reasonable assumptions of exchangeability, for instance, if the samples have been properly shuffled, any partial sum of Equation 3.2 is an unbiased estimator of the full sum, albeit noisy. So, updating the parameters from partial sums corresponds to doing more gradient steps 

37

---

<!-- Trang 38 -->
for the same computational budget, with noisier estimates of the gradient. Due to the redundancy in the data, this happens to be a far more efficient strategy. 

We saw in § 2.1 that processing a batch of samples small enough to fit in the computing device’s memory is generally as fast as processing a single one. Hence, the standard approach is to split the full set 𝒟 into **<u>batches</u>** <u>, and to update</u> the parameters from the estimate of the gradient computed from each. This is called mini-batch stochastic gradient descent, or **<u>stochastic gradi</u>** - **<u>ent descent</u>** <u>(</u> **<u>SGD</u>** <u>) for short.</u> 

It is important to note that this process is extremely gradual, and that the number of minibatches and gradient steps are typically of the order of several million. 

As with many algorithms, intuition breaks down in high dimensions, and although it may seem that this procedure would be easily trapped in a local minimum, in reality, due to the number of parameters, the design of the models, and the stochasticity of the data, its efficiency is far greater than one might expect. 

Plenty of variations of this standard strategy have been proposed. The most popular one is 

38

---

<!-- Trang 39 -->
**<u>Adam</u>** [Kingma and Ba, 2014], which keeps running estimates of the mean and variance of each component of the gradient, and normalizes them automatically, avoiding scaling issues and different training speeds in different parts of a model. 

39

---

<!-- Trang 40 -->
# _3.4 Backpropagation_ 

Using **<u>gradient descent</u>** requires a technical means to compute _∇_ 𝓁 _|w_ ( _w_ ) where 𝓁 = _L_ ( _f_ ( _x_ ; _w_ ); _y_ ). Given that _f_ and _L_ are both compositions of standard tensor operations, as for any mathematical expression, the **<u>chain rule</u>** from differential calculus allows us to get an expression of it. 

For the sake of making notation lighter, we will not specify at which point gradients are computed, since the context makes it clear. 



<!-- Start of picture text -->
f ( d ) ( · ; wd )<br>x ( d− 1) x ( d )<br>×Jf ( d ) |x<br>∇ 𝓁 |x ( d− 1) ∇ 𝓁 |x ( d )<br>×Jf ( d ) |w<br>∇ 𝓁 |wd<br><!-- End of picture text -->

Figure 3.3: _Given a model f_ = _f_<sup>(</sup><sup>_D_)</sup> _◦··· ◦ f_<sup>(1)</sup> _, the forward pass computes the outputs x_<sup>(</sup><sup>_d_)</sup> _of the f_<sup>(</sup><sup>_d_)</sup> _in order (top, black). The backward pass computes the gradients of the loss with respect to the activations x_<sup>(</sup><sup>_d_)</sup> _(bottom, blue) and the parameters wd (bottom, red) backward by multiplying them by the Jacobians._ 

40

---

<!-- Trang 41 -->
# _Forward and backward passes_ 

Consider the simple case of a composition of mappings: 



<!-- Start of picture text -->
f =  f ( D ) ◦ f ( D− 1) ◦··· ◦ f (1) .<br><!-- End of picture text -->

The output of _f_ ( _x_ ; _w_ ) can be computed by starting with _x_<sup>(0)</sup> = _x_ and applying iteratively: 



<!-- Start of picture text -->
x ( d− 1) ; wd ,<br>x ( d ) =  f ( d )� �<br><!-- End of picture text -->

with _x_<sup>(</sup><sup>_D_)</sup> as the final value. 

The individual scalar values of these intermediate results _x_<sup>(</sup><sup>_d_)</sup> are traditionally called **<u>acti</u>** - **<u>vations</u>** in reference to neuron activations, the value _D_ is the **<u>depth</u>** of the model, the individual mappings _f_<sup>(</sup><sup>_d_)</sup> are referred to as **<u>layers</u>** <u>,</u> as we will see in § 4.1, and their sequential evaluation is the **<u>forward pass</u>** (see Figure 3.3, top). 

Conversely, the gradient _∇_ 𝓁 _|x_ ( _d−_ 1) of the loss with respect to the output _x_<sup>(</sup><sup>_d−_1)</sup> of _f_<sup>(</sup><sup>_d−_1)</sup> is the product of the gradient _∇_ 𝓁 _|x_ ( _d_ ) with respect to the output of _f_<sup>(</sup><sup>_d_)</sup> multiplied by the Jacobian _Jf_ ( _d−_ 1) _|x_ of _f_<sup>(</sup><sup>_d−_1)</sup> with respect to its variable _x_ . Thus, the gradients with respect to the outputs of all the _f_<sup>(</sup><sup>_d_)</sup> s can be computed recursively backward, starting with _∇_ 𝓁 _|x_ ( _D_ ) = _∇L|x_ . 

41

---

<!-- Trang 42 -->
And the gradient that we are interested in for training, that is _∇_ 𝓁 _|wd_ , is the gradient with respect to the output of _f_<sup>(</sup><sup>_d_)</sup> multiplied by the Jacobian _Jf_ ( _d_ ) _|w_ of _f_<sup>(</sup><sup>_d_)</sup> with respect to the parameters. 

This iterative computation of the gradients with respect to the intermediate activations, combined with that of the gradients with respect to the layers’ parameters, is the **<u>backward pass</u>** (see Figure 3.3, bottom). The combination of this computation with the procedure of gradient descent is called **<u>backpropagation</u>** <u>.</u> 

In practice, the implementation details of the forward and backward passes are hidden from programmers. Deep learning frameworks are able to automatically construct the sequence of operations to compute gradients. 

A particularly convenient algorithm is **<u>Autograd</u>** [Baydin et al., 2015], which tracks tensor operations and builds, on the fly, the combination of operators for gradients. Thanks to this, a piece of imperative programming that manipulates tensors can automatically compute the gradient of any quantity with respect to any other. 

42

---

<!-- Trang 43 -->
# _Resource usage_ 

Regarding the **<u>computational cost</u>** <u>,</u> as we will see, the bulk of the computation goes into linear operations, each requiring one matrix product for the forward pass and two for the products by the Jacobians for the backward pass, making the latter roughly twice as costly as the former. 

The **<u>memory requirement</u>** during inference is roughly equal to that of the most demanding individual layer. For training, however, the backward pass requires keeping the activations computed during the forward pass to compute the Jacobians, which results in a memory usage that grows proportionally to the model’s depth. Techniques exist to trade the memory usage for computation by either relying on **<u>reversible layers</u>** [Gomez et al., 2017], or using **<u>checkpointing</u>** <u>,</u> which consists of storing activations for some layers only and recomputing the others on the fly with partial forward passes during the backward pass [Chen et al., 2016]. 

# _Vanishing gradient_ 

A key historical issue when training a large network is that when the gradient propagates backwards through an operator, it may be scaled by a 

43

---

<!-- Trang 44 -->
multiplicative factor, and consequently decrease or increase exponentially when it traverses many layers. A standard method to prevent it from exploding is **<u>gradient norm clipping</u>** <u>, which con-</u> sists of re-scaling the gradient to set its norm to a fixed threshold if it is above it [Pascanu et al., 2013]. 

When the gradient decreases exponentially, this is called the **<u>vanishing gradient</u>** <u>, and it may make</u> the training impossible, or, in its milder form, cause different parts of the model to be updated at different speeds, degrading their coadaptation [Glorot and Bengio, 2010]. 

As we will see in Chapter 4, multiple techniques have been developed to prevent this from happening, reflecting a change in perspective that was crucial to the success of deep-learning: instead of trying to improve generic optimization methods, the effort shifted to engineering the models themselves to make them optimizable. 

44

---

<!-- Trang 45 -->
# _3.5 The value of depth_ 

As the term “deep learning” indicates, useful models are generally compositions of long series of mappings. Training them with **<u>gradient descent</u>** results in a sophisticated co-adaptation of the mappings, even though this procedure is gradual and local. 

We can illustrate this behavior with a simple model R<sup>2</sup> _→_ R<sup>2</sup> that combines eight layers, each multiplying its input by a 2 _×_ 2 matrix and applying Tanh per component, with a final linear classifier. This is a simplified version of the standard **<u>Multi</u>** - **<u>Layer Perceptron</u>** that we will see in § 5.1. 

If we train this model with **<u>SGD</u>** and **<u>cross</u>** - **<u>en</u>** - **<u>tropy</u>** on a toy binary classification task (Figure 3.4, top left), the matrices co-adapt to deform the space until the classification is correct, which implies that the data have been made linearly separable before the final affine operation (Figure 3.4, bottom right). 

Such an example gives a glimpse of what a deep model can achieve; however, it is partially misleading due to the low dimension of both the signal to process and the internal representations. Everything is kept in 2D here for the sake of 

45

---

<!-- Trang 46 -->
<!-- Start of picture text -->
d  = 0 d  = 1 d  = 2<br>d  = 3 d  = 4 d  = 5<br>d  = 6 d  = 7 d  = 8<br><!-- End of picture text -->

Figure 3.4: _Each plot shows the deformation of the space and the resulting positioning of the training points in_ R<sup>2</sup> _after d layers of processing, starting with the input to the model itself (top left). The oblique line in the last plot (bottom right) shows the final affine decision._ 

46

---

<!-- Trang 47 -->
visualization, while real models take advantage of representations in high dimensions, which, in particular, facilitates the optimization by providing many degrees of freedom. 

Empirical evidence accumulated over twenty years demonstrates that state-of-the-art performance across application domains necessitates models with tens of layers, such as **<u>residual net</u>** - **<u>works</u>** (see § 5.2) or **<u>Transformers</u>** (see § 5.3). 

Theoretical results show that, for a fixed computational budget or number of parameters, increasing the depth leads to a greater complexity of the resulting mapping [Telgarsky, 2016]. 

47

---

<!-- Trang 48 -->
# _3.6 Training protocols_ 

Training a deep network requires defining a protocol to make the most of computation and data, and to ensure that performance will be good on new data. 

As we saw in § 1.3, the performance on the training samples may be misleading, so in the simplest setup one needs at least two sets of samples: one is a **<u>training set</u>** <u>, used to optimize the model</u> parameters, and the other is a **<u>test set</u>** <u>, to evaluate</u> the performance of the trained model. 

Additionally, there are usually **<u>hyper</u>** - **<u>parame</u>** - **<u>ters</u>** to adapt, in particular, those related to the model architecture, the learning rate, and the regularization terms in the loss. In that case, one needs a **<u>validation set</u>** that is disjoint from both the training and test sets to assess the best configuration. 

The full training is usually decomposed into **<u>epochs</u>** <u>,</u> each of which corresponds to going through all the training examples once. The usual dynamic of the losses is that the training loss decreases as long as the optimization runs, while the validation loss may reach a minimum after a certain number of epochs and then start to increase, reflecting an **<u>overf</u>** i **<u>tting</u>** regime, as 

48

---

<!-- Trang 49 -->
<!-- Start of picture text -->
Overfitting<br>Loss<br>Validation<br>Training<br>Number of epochs<br><!-- End of picture text -->

Figure 3.5: _As training progresses, a model’s performance is usually monitored through losses. The training loss is the one driving the optimization process and goes down, while the validation loss is estimated on an other set of examples to assess the overfitting of the model. Overfitting appears when the model starts to take into account random structures specific to the training set at hand, resulting in the validation loss starting to increase._ 

introduced in § 1.3 and illustrated in Figure 3.5. 

Paradoxically, although they should suffer from severe overfitting due to their capacity, large models usually continue to improve as training progresses. This may be due to the **<u>inductive bias</u>** of the model becoming the main driver of optimization when performance is near perfect 

49

---

<!-- Trang 50 -->
on the training set [Belkin et al., 2018]. 

An important design choice is the **<u>learning rate schedule</u>** during training, that is, the specification of the value of the **<u>learning rate</u>** at each iteration of the gradient descent. The general policy is that the learning rate should be initially large to avoid having the optimization being trapped in a bad local minimum early, and that it should get smaller so that the optimized parameter values do not bounce around and reach a good minimum in a narrow valley of the loss landscape. 

The training of very large models may take months on thousands of powerful GPUs and have a financial cost of several million dollars. At this scale, the training may involve many manual interventions, informed, in particular, by the dynamics of the loss evolution. 

# _Fine-tuning_ 

It is often beneficial to adapt an already trained model to a new task, referred to as a **<u>downstream task</u>** <u>.</u> 

It can be because the amount of data for the original task is plentiful, while they are limited for the downstream task, and the two tasks share enough similarities that statistical struc- 

50

---

<!-- Trang 51 -->
tures learned for the first provide a good inductive bias for the second. It can also be to limit the training cost by reusing the patterns encoded in an existing model. 

Adapting a **<u>pre</u>** - **<u>trained model</u>** to a specific task is achieved with **<u>f</u>** i **<u>ne</u>** - **<u>tuning</u>** <u>, which is a standard</u> training procedure for the downstream task, but which starts from the pre-trained model instead of using a random initialization. 

This is the main strategy for most computer vision applications which generally use a model pre-trained for classification on ImageNet [Deng et al., 2009] (see § 6.3 and § 6.4), and it is also how purely generative pre-trained **<u>Large Lan</u>** - **<u>guage Models</u>** are re-purposed as assistant-like models, able to produce interactive dialogues (see § 7.1). 

We come back to techniques to cope with limited resources in inference and for fine-tuning in Chapter 8. 

51

---

<!-- Trang 52 -->
# _3.7 The benefits of scale_ 

There is an accumulation of empirical results showing that performance, for instance, estimated through the loss on test data, improves with the amount of data according to remarkable **<u>scaling laws</u>** <u>, as long as the model size increases</u> correspondingly [Kaplan et al., 2020] (see Figure 3.6). 

Benefiting from these scaling laws in the multibillion sample regime is possible in part thanks to the structure of deep models which can be scaled up arbitrarily, as we will see, by increasing the number of layers or feature dimensions. But it is also made possible by the distributed nature of the computation they implement, and by the **<u>stochastic gradient descent</u>** <u>, which requires only</u> a fraction of the data at a time and can operate with datasets whose size is orders of magnitude greater than that of the computing device’s memory. This has resulted in an exponential growth of the models, as illustrated in Figure 3.7. 

Typical vision models have 10–100 million **<u>train</u>** - **<u>able parameters</u>** and require 10<sup>18</sup> –10<sup>19</sup> FLOPs for training [He et al., 2015; Sevilla et al., 2022]. Language models have from 100 million to hundreds of billions of trainable parameters and re- 

52

---

<!-- Trang 53 -->
<!-- Start of picture text -->
Compute (peta-FLOP/s-day)<br>Dataset size (tokens)<br>Number of parameters<br>Test loss<br>Test loss<br>Test loss<br><!-- End of picture text -->

Figure 3.6: _Test loss of a language model vs. the amount of computation in petaflop/s-day, the dataset size in tokens, that is fragments of words, and the model size in parameters [Kaplan et al., 2020]._ 

53

---

<!-- Trang 54 -->
|**Dataset**|**Year**|**Nb. of images**|**Size**|
|---|---|---|---|
|ImageNet|2012|1.2M|150Gb|
|Cityscape|2016|25K|60Gb|
|LAION-5B|2022|5.8B|240Tb|
|**Dataset**|**Year**|**Nb. of books**|**Size**|
|WMT-18-de-en|2018|14M|8Gb|
|The Pile|2020|1.6B|825Gb|
|OSCAR|2020|12B|6Tb|



Table 3.1: _Some examples of publicly available datasets. The equivalent number of books is an indicative estimate for 250 pages of 2000 characters per book._ 

quire 10<sup>20</sup> –10<sup>23</sup> FLOPs for training [Devlin et al., 2018; Brown et al., 2020; Chowdhery et al., 2022; Sevilla et al., 2022]. These latter models require machines with multiple high-end GPUs. 

Training these large models is impossible using datasets with a detailed ground-truth costly to produce, which can only be of moderate size. Instead, it is done with datasets automatically produced by combining data available on the internet with minimal curation, if any. These sets may combine multiple modalities, such as text and images from web pages, or sound and images from videos, which can be used for largescale supervised training. 

As of 2024, the most powerful models are the 

54

---

<!-- Trang 55 -->
<!-- Start of picture text -->
1GWh<br>PaLM<br>10 24<br>GPT-3 LaMDA<br>AlphaZero Whisper<br>ViT<br>1MWh<br>AlphaGo GPT-2 CLIP-ViT<br>10 21<br>BERT<br>Transformer<br>GPT<br>ResNet<br>1KWh<br>VGG16<br>10 18 AlexNet GoogLeNet<br>2015 2020<br>Year<br>Training cost (FLOP)<br><!-- End of picture text -->

Figure 3.7: _Training costs in number of FLOP of some landmark models [Sevilla et al., 2023]. The colors indicate the domains of application: Computer Vision (blue), Natural Language Processing (red), or other (black). The dashed lines correspond to the energy consumption using A100s SXM in 16-bit precision. For reference, the total electricity consumption in the US in 2021 was_ 3920 _TWh._ 

55

---

<!-- Trang 56 -->
so-called **<u>Large Language Models</u>** <u>(</u> **<u>LLMs</u>** <u>), which</u> we will see in § 5.3 and § 7.1, trained on extremely large text datasets (see Table 3.1). 

56

---

<!-- Trang 57 -->
PART II
DEEP MODELS
57

---

<!-- Trang 58 -->
# _Chapter 4 Model Components_ 

A deep model is nothing more than a complex tensorial computation that can ultimately be decomposed into standard mathematical operations from linear algebra and analysis. Over the years, the field has developed a large collection of high-level modules with a clear semantic, and complex models combining these modules, which have proven to be effective in specific application domains. 

Empirical evidence and theoretical results show that greater performance is achieved with deeper architectures, that is, long compositions of mappings. As we saw in section § 3.4, training such a model is challenging due to the **<u>vanishing gra</u>** - **<u>dient</u>** <u>, and multiple important technical contri-</u> butions have mitigated this issue. 

58

---

<!-- Trang 59 -->
# _4.1 The notion of layer_ 

We call **<u>layers</u>** standard complex compounded tensor operations that have been designed and empirically identified as being generic and efficient. They often incorporate trainable parameters and correspond to a convenient level of granularity for designing and describing large deep models. The term is inherited from simple multi-layer neural networks, even though modern models may take the form of a complex graph of such modules, incorporating multiple parallel pathways. 



<!-- Start of picture text -->
Y<br>4 × 4<br>g n =4<br>f<br>×K<br>32 × 32<br>X<br><!-- End of picture text -->

In the following pages, I try to stick to the convention for model depiction illustrated above: 

- operators / layers are depicted as boxes, 

- darker coloring indicates that they embed 

- trainable parameters, 

- non-default valued hyper-parameters are 

59

---

<!-- Trang 60 -->
added in blue on their right, 

- a dashed outer frame with a multiplicative 

- factor indicates that a group of layers is replicated in series, each with its own set of trainable parameters, if any, and 

- in some cases, the dimension of their output is 

- specified on the right when it differs from their input. 

Additionally, layers that have a complex internal structure are depicted with a greater height. 

60

---

<!-- Trang 61 -->
# _4.2 Linear layers_ 

The most important modules in terms of computation and number of parameters are the **<u>Linear layers</u>** <u>.</u> They benefit from decades of research and engineering in algorithmic and chip design for matrix operations. 

Note that the term “linear” in deep learning generally refers improperly to an **<u>af</u>** fi **<u>ne operation</u>** <u>,</u> which is the sum of a linear expression and a constant bias. 

## _Fully connected layers_ 

The most basic linear layer is the **<u>fully connected layer</u>** <u>, parameterized by a trainable</u> **<u>weight ma</u>** - **<u>trix</u>** _W_ of size _D_<sup>_′_</sup> _× D_ and **<u>bias vector</u>** _b_ of dimension _D_<sup>_′_</sup> . It implements an affine transformation generalized to arbitrary tensor shapes, where the supplementary dimensions are interpreted as vector indexes. Formally, given an input _X_ of dimension _D_ 1 _×···× DK × D_ , it computes an output _Y_ of dimension _D_ 1 _×···× DK × D_<sup>_′_</sup> with 



<!-- Start of picture text -->
∀d 1 ,...,dK,<br>Y  [ d 1 ,...,dK ] =  WX [ d 1 ,...,dK ]+ b.<br><!-- End of picture text -->

While at first sight such an affine operation 

61

---

<!-- Trang 62 -->
seems limited to geometric transformations such as rotations, symmetries, and translations, it can in fact do more than that. In particular, projections for dimension reduction or signal filtering, but also, from the perspective of the dot product being a measure of similarity, a matrix-vector product can be interpreted as computing matching scores between the queries, as encoded by the input vectors, and keys, as encoded by the matrix rows. 

As we saw in § 3.3, the gradient descent starts with the **<u>parameters’ random initialization</u>** <u>.</u> If this is done too naively, as seen in § 3.4, the network may suffer from exploding or vanishing activations and gradients [Glorot and Bengio, 2010]. Deep learning frameworks implement initialization methods that in particular scale the random parameters according to the dimension of the input to keep the variance of the activations constant and prevent pathological behaviors. 

# _Convolutional layers_ 

A linear layer can take as input an arbitrarilyshaped tensor by reshaping it into a vector, as long as it has the correct number of coefficients. However, such a layer is poorly adapted to deal- 

62

---

<!-- Trang 63 -->
<!-- Start of picture text -->
Y Y<br>ϕ ψ<br>X X<br>Y Y<br>ϕ ψ<br>X X<br>... ...<br>Y Y<br>ϕ ψ<br>X X<br>1D transposed<br>1D convolution<br>convolution<br><!-- End of picture text -->

Figure 4.1: _A 1D convolution (left) takes as input a D × T tensor X, applies the same affine mapping ϕ_ ( _·_ ; _w_ ) _to every sub-tensor of shape D × K, and stores the resulting D_<sup>_′_</sup> _×_ 1 _tensors into Y . A 1D transposed convolution (right) takes as input a D × T tensor, applies the same affine mapping ψ_ ( _·_ ; _w_ ) _to every subtensor of shape D ×_ 1 _, and sums the shifted resulting D_<sup>_′_</sup> _× K tensors. Both can process inputs of different sizes._ 

63

---

<!-- Trang 64 -->
<!-- Start of picture text -->
D<br>W<br>H<br>ϕ ψ<br>Y X<br>X Y<br>2D transposed<br>2D convolution<br>convolution<br><!-- End of picture text -->

Figure 4.2: _A 2D convolution (left) takes as input a D × H × W tensor X, applies the same affine mapping ϕ_ ( _·_ ; _w_ ) _to every sub-tensor of shape D × K × L, and stores the resulting D_<sup>_′_</sup> _×_ 1 _×_ 1 _tensors into Y . A 2D transposed convolution (right) takes as input a D × H × W tensor, applies the same affine mapping ψ_ ( _·_ ; _w_ ) _to every D ×_ 1 _×_ 1 _sub-tensor, and sums the shifted resulting D_<sup>_′_</sup> _× K × L tensors into Y ._ 

ing with large tensors, since the number of parameters and number of operations are proportional to the product of the input and output dimensions. For instance, to process an RGB image of size 256 _×_ 256 as input and compute a result of the same size, it would require approximately 4 _×_ 10<sup>10</sup> parameters and multiplications. 

Besides these practical issues, most of the highdimension signals are strongly structured. For 

64

---

<!-- Trang 65 -->
<!-- Start of picture text -->
Y<br>Y ϕ<br>X<br>ϕ<br>p  = 2<br>X<br>Padding<br>Y<br>Y<br>ϕ<br>X ϕ<br>X<br>s  = 2 ...<br>d  = 2<br>Stride<br>Dilation<br><!-- End of picture text -->

Figure 4.3: _Beside its kernel size and number of input / output channels, a convolution admits three hyperparameters: the stride s (left) modulates the step size when going through the input tensor, the padding p (top right) specifies how many zero entries are added around the input tensor before processing it, and the dilation d (bottom right) parameterizes the index count between coefficients of the filter._ 

65

---

<!-- Trang 66 -->
instance, images exhibit short-term correlations and statistical stationarity with respect to translation, scaling, and certain symmetries. This is not reflected in the **<u>inductive bias</u>** of a fully connected layer, which completely ignores the signal structure. 

To leverage these regularities, the tool of choice is **<u>convolutional layers</u>** <u>, which are also affine, but</u> process time-series or 2D signals locally, with the same operator everywhere. 

A **<u>1D convolution</u>** is mainly defined by three **<u>hy</u>** - **<u>per</u>** - **<u>parameters</u>** <u>: its</u> **<u>kernel size</u>** _K_ , its number of input channels _D_ , its number of output channels _D_<sup>_′_</sup> , and by the trainable parameters _w_ of an affine mapping _ϕ_ ( _·_ ; _w_ ) : R<sup>_D×K_</sup> _→_ R<sup>_D′×_1</sup> _._ 

It can process any tensor _X_ of size _D × T_ with _T ≥ K_ , and applies _ϕ_ ( _·_ ; _w_ ) to every sub-tensor of size _D × K_ of _X_ , storing the results in a tensor _Y_ of size _D_<sup>_′_</sup> _×_ ( _T − K_ +1), as pictured in Figure 4.1 (left). 

A **<u>2D convolution</u>** is similar but has a _K × L_ kernel and takes as input a _D × H × W_ tensor (see Figure 4.2, left). 

Both operators have for trainable parameters those of _ϕ_ that can be envisioned as _D_<sup>_′_</sup> **<u>f</u>** i **<u>lters</u>** 

66

---

<!-- Trang 67 -->
of size _D × K_ or _D × K × L_ respectively, and a **<u>bias vector</u>** of dimension _D_<sup>_′_</sup> . 

Such a layer is **<u>equivariant</u>** to translation, meaning that if the input signal is translated, the output is similarly transformed. This property results in a desirable **<u>inductive bias</u>** when dealing with a signal whose distribution is invariant to translation. 

They also admit three additional **<u>hyper</u>** - **<u>parame</u>** - **<u>ters</u>** <u>, illustrated on Figure 4.3:</u> 

• The **<u>padding</u>** specifies how many zero coefficients should be added around the input tensor before processing it, particularly to maintain the tensor size when the kernel size is greater than one. Its default value is 0. 

- The **<u>stride</u>** specifies the step size used when go- 

- ing through the input, allowing one to reduce the output size geometrically by using large steps. Its default value is 1. 

• The **<u>dilation</u>** specifies the index count between the filter coefficients of the local affine operator. Its default value is 1, and greater values correspond to inserting zeros between the coefficients, which increases the filter / kernel size while keeping the number of trainable parame- 

67

---

<!-- Trang 68 -->
<!-- Start of picture text -->
W<br>H<br>Model depth<br><!-- End of picture text -->

Model depth 

Figure 4.4: _Given an activation in a series of convolution layers, here in red, its_ **_<u>receptive f</u>_** _i_ **_<u>eld</u>_** _is the area in the input signal, in blue, that modulates its value. Each intermediate convolutional layer increases the width and height of that area by roughly those of the kernel._ 

ters unchanged. 

Except for the number of channels, a convolution’s output is usually smaller than its input. In the 1D case without padding nor dilation, if the input is of size _T_ , the kernel of size _K_ , and the stride is _S_ , the output is of size _T_<sup>_′_</sup> = ( _T − K_ ) _/S_ +1. 

Given an activation computed by a convolutional layer, or the vector of values for all the channels at a certain location, the portion of the input 

68

---

<!-- Trang 69 -->
signal that it depends on is called its **<u>receptive f</u>** i **<u>eld</u>** (see Figure 4.4). One of the _H × W_ subtensors corresponding to a single channel of a _D × H × W_ activation tensor is called an **<u>activa</u>** - **<u>tion map</u>** <u>.</u> 

Convolutions are used to recombine information, generally to reduce the spatial size of the representation, in exchange for a greater number of channels, which translates into a richer local representation. They can implement differential operators such as edge-detectors, or template matching mechanisms. A succession of such layers can also be envisioned as a compositional and hierarchical representation [Zeiler and Fergus, 2014], or as a diffusion process in which information can be transported by half the kernel size when passing through a layer. 

A converse operation is the **<u>transposed convo</u>** - **<u>lution</u>** that also consists of a localized affine operator, defined by similar hyper and trainable parameters as the convolution, but which, for instance, in the 1D case, applies an affine mapping _ψ_ ( _·_ ; _w_ ) : R<sup>_D×_1</sup> _→_ R<sup>_D′×K_</sup> _,_ to every _D ×_ 1 sub-tensor of the input, and sums the shifted _D_<sup>_′_</sup> _× K_ resulting tensors to compute its output. Such an operator increases the size of the signal and can be understood intuitively as a synthe- 

69

---

<!-- Trang 70 -->
sis process (see Figure 4.1, right, and Figure 4.2, right). 

A series of convolutional layers is the usual architecture for mapping a large-dimension signal, such as an image or a sound sample, to a lowdimension tensor. This can be used, for instance, to get class scores for classification or a compressed representation. Transposed convolution layers are used the opposite way to build a largedimension signal from a compressed representation, either to assess that the compressed representation contains enough information to reconstruct the signal or for synthesis, as it is easier to learn a density model over a low-dimension representation. We will revisit this in § 5.2. 

70

---

<!-- Trang 71 -->
# _4.3 Activation functions_ 

If a network were combining only linear components, it would itself be a linear operator, so it is essential to have **<u>non</u>** - **<u>linear operations</u>** <u>.</u> These are implemented in particular with **<u>activa</u>** - **<u>tion functions</u>** <u>, which are layers that transform</u> each component of the input tensor individually through a mapping, resulting in a tensor of the same shape. 

There are many different activation functions, but the most used is the **<u>Rectif</u>** i **<u>ed Linear Unit</u>** <u>(</u> **<u>ReLU</u>** <u>)</u> [Glorot et al., 2011], which sets negative values to zero and keeps positive values unchanged (see Figure 4.5, top right): 



<!-- Start of picture text -->
0 if x <  0 ,<br>relu( x ) =<br>x otherwise .<br>�<br><!-- End of picture text -->

Given that the core training strategy of deeplearning relies on the gradient, it may seem problematic to have a mapping that is not differentiable at zero and constant on half the real line. However, the main property gradient descent requires is that the gradient is informative on average. Parameter initialization and data normalization make half of the activations positive 

71

---

<!-- Trang 72 -->
<!-- Start of picture text -->
Tanh ReLU<br>Leaky ReLU GELU<br><!-- End of picture text -->

Figure 4.5: _Activation functions._ 

when the training starts, ensuring that this is the case. 

Before the generalization of ReLU, the standard activation function was the **<u>hyperbolic tangent</u>** <u>(</u> **<u>Tanh</u>** <u>, see Figure 4.5, top left) which saturates</u> exponentially fast on both the negative and positive sides, aggravating the vanishing gradient. 

Other popular activation functions follow the same idea of keeping positive values unchanged and squashing the negative values. **<u>Leaky ReLU</u>** [Maas et al., 2013] applies a small positive multi- 

72

---

<!-- Trang 73 -->
plying factor to the negative values (see Figure 4.5, bottom left): 



<!-- Start of picture text -->
ax  if  x <  0 ,<br>leakyrelu( x ) =<br>x  otherwise .<br>�<br><!-- End of picture text -->

And **<u>GELU</u>** [Hendrycks and Gimpel, 2016] is defined using the cumulative distribution function of the Gaussian distribution, that is: 



<!-- Start of picture text -->
gelu( x ) =  xP ( Z ≤ x ) ,<br><!-- End of picture text -->

where _Z ∼_ 𝒩 (0 _,_ 1). It roughly behaves like a smooth ReLU (see Figure 4.5, bottom right). 

The choice of an activation function, in particular among the variants of ReLU, is generally driven by empirical performance. 

73

---

<!-- Trang 74 -->
# _4.4 Pooling_ 

A classical strategy to reduce the signal size is to use a **<u>pooling</u>** operation that combines multiple activations into one that ideally summarizes the information. The most standard operation of this class is the **<u>max pooling</u>** layer, which, similarly to convolution, can operate in 1D and 2D and is defined by a **<u>kernel size</u>** <u>.</u> 

In its standard form, this layer computes the maximum activation per channel, over nonoverlapping sub-tensors of spatial size equal to the kernel size. These values are stored in a result tensor with the same number of channels as the input, and whose spatial size is divided by the kernel size. As with the convolution, this operator has three **<u>hyper</u>** - **<u>parameters</u>** <u>:</u> **<u>padding</u>** <u>,</u> **<u>stride</u>** <u>, and</u> **<u>dilation</u>** <u>, with the stride being equal</u> to the kernel size by default. A smaller stride results in a larger resulting tensor, following the same formula as for convolutions (see § 4.2). 

The max operation can be intuitively interpreted as a logical disjunction, or, when it follows a series of **<u>convolutional layers</u>** that compute local scores for the presence of parts, as a way of encoding that at least one instance of a part is present. It loses precise location, making it 

74

---

<!-- Trang 75 -->
<!-- Start of picture text -->
Y<br>max<br>X<br>Y<br>max<br>X<br>...<br>Y<br>max<br>X<br>1D max pooling<br><!-- End of picture text -->

Figure 4.6: _A 1D max pooling takes as input a D × T tensor X, computes the max over non-overlapping_ 1 _× L sub-tensors (in blue) and stores the resulting values (in red) in a D ×_ ( _T/L_ ) _tensor Y ._ 

75

---

<!-- Trang 76 -->
**<u>invariant</u>** to local deformations. 

A standard alternative is the **<u>average pooling</u>** layer that computes the average instead of the maximum over the sub-tensors. This is a linear operation, whereas max pooling is not. 

76

---

<!-- Trang 77 -->
# _4.5 Dropout_ 

Some layers have been designed to explicitly facilitate training or improve the learned representations. 

One of the main contributions of that sort was **<u>dropout</u>** [Srivastava et al., 2014]. Such a layer has no trainable parameters, but one hyperparameter, _p_ , and takes as input a tensor of arbitrary shape. 

It is usually switched off during testing, in which case its output is equal to its input. When it is active, it has a probability _p_ of setting to zero each activation of the input tensor independently, and it re-scales all the activations by a factor of 1 _−_ <u>1</u> _p_ to maintain the expected value unchanged (see Figure 4.7). 

The motivation behind dropout is to favor meaningful individual activation and discourage group representation. Since the probability that a group of _k_ activations remains intact through a dropout layer is (1 _− p_ )<sup>_k_</sup> , joint representations become unreliable, making the training procedure avoid them. It can also be seen as a noise injection that makes the training more robust. 

When dealing with images and 2D tensors, the 

77

---

<!-- Trang 78 -->
<!-- Start of picture text -->
Y Y<br>10 1 1 1 1 10 1 1 1 10<br>1 10 1 10 1 1 1 1 1 1 1<br>× 11 11 101 11 11 110 11 101 110 11 × 1 −p<br>10 1 1 10 1 1 1 1 1 1<br>X X<br>Train Test<br><!-- End of picture text -->

Figure 4.7: _Dropout can process a tensor of arbitrary shape. During training (left), it sets activations at random to zero with probability p and applies a multiplying factor to keep the expected values unchanged. During test (right), it keeps all the activations unchanged._ 

short-term correlation of the signals and the resulting redundancy negate the effect of dropout, since activations set to zero can be inferred from their neighbors. Hence, dropout for 2D tensors sets entire channels to zero instead of individual activations (see Figure 4.8). 

Although dropout is generally used to improve training and is inactive during inference, it can be used in certain setups as a randomization strategy, for instance, to estimate empirically confidence scores [Gal and Ghahramani, 2015]. 

78

---

<!-- Trang 79 -->
<!-- Start of picture text -->
D<br>H,W<br>B<br>× 1 1 0 1 0 0 1 × 1<br>1 −p<br>Train Test<br><!-- End of picture text -->

Figure 4.8: _2D signals such as images generally exhibit strong short-term correlation and individual activations can be inferred from their neighbors. This redundancy nullifies the effect of the standard unstructured dropout, so the usual dropout layer for 2D tensors drops entire channels instead of individual values._ 

79

---

<!-- Trang 80 -->
# _4.6 Normalizing layers_ 

An important class of operators to facilitate the training of deep architectures are the **<u>normaliz</u>** - **<u>ing layers</u>** <u>, which force the empirical mean and</u> variance of groups of activations. 

The main layer in that family is **<u>batch normal</u>** - **<u>ization</u>** [Ioffe and Szegedy, 2015], which is the only standard layer to process batches instead of individual samples. It is parameterized by a hyper-parameter _D_ and two series of trainable scalar parameters _β_ 1 _,...,βD_ and _γ_ 1 _,...,γD_ . 

Given a batch of _B_ samples _x_ 1 _,...,xB_ of dimension _D_ , it first computes for each of the _D_ components an empirical mean _m_ ˆ _d_ and variance ˆ _vd_ across the batch: 



<!-- Start of picture text -->
B<br>m ˆ d  = B 1 � xb,d<br>b =1<br>B<br>v ˆ d  = B 1 �( xb,d − m ˆ d ) 2 ,<br>b =1<br><!-- End of picture text -->

from which it computes for every component _xb,d_ a normalized value _zb,d_ , with empirical mean 0 and variance 1, and from it the final result value _yb,d_ with mean _βd_ and standard de- 

80

---

<!-- Trang 81 -->
<!-- Start of picture text -->
D<br>H,W<br>B<br>γ d  ·  + β d γ d,h,w  ·  + β d,h,w<br>( · − m ˆ d ) / √ v ˆ d  + ϵ ( · − m ˆ b ) / √ v ˆ b  + ϵ<br>batchnorm layernorm<br><!-- End of picture text -->

Figure 4.9: _Batch normalization (left) normalizes in mean and variance each group of activations for a given d, and scales/shifts that same group of activation with learned parameters for each d. Layer normalization (right) normalizes each group of activations for a certain b, and scales/shifts each group of activations for a given d,h,w with learned parameters indexed by the same._ 

81

---

<!-- Trang 82 -->
viation _γd_ : 



<!-- Start of picture text -->
∀b, zb,d  = xb,d − m ˆ d<br>√ v ˆ d  + ϵ<br>yb,d  =  γdzb,d  + βd.<br><!-- End of picture text -->

Because this normalization is defined across a batch, it is done only during training. During testing, the layer transforms individual samples according to the _m_ ˆ _d_ s and ˆ _vd_ s estimated with a moving average over the full training set, which boils down to a fixed affine transformation per component. 

The motivation behind batch normalization was to avoid that a change in scaling in an early layer of the network during training impacts all the layers that follow, which then have to adapt their trainable parameters accordingly. Although the actual mode of action may be more complicated than this initial motivation, this layer considerably facilitates the training of deep models. 

In the case of 2D tensors, to follow the principle of convolutional layers of processing all locations similarly, the normalization is done per-channel across all 2D positions, and _β_ and _γ_ remain vectors of dimension _D_ so that the scaling/shift does not depend on the 2D position. Hence, if the tensor to be processed is 

82

---

<!-- Trang 83 -->
of shape _B × D × H × W_ , the layer computes ( ˆ _md,v_ ˆ _d_ ), for _d_ = 1 _,...,D_ from the corresponding _B × H × W_ slice, normalizes it accordingly, and finally scales and shifts its components with the trainable parameters _βd_ and _γd_ . 

So, given a _B × D_ tensor, batch normalization normalizes it across _b_ and scales/shifts it according to _d_ , which can be implemented as a component-wise product by _γ_ and a sum with _β_ . Given a _B × D × H × W_ tensor, it normalizes across _b,h,w_ and scales/shifts according to _d_ (see Figure 4.9, left). 

This can be generalized depending on these dimensions. For instance, **<u>layer normalization</u>** [Ba et al., 2016] computes moments and normalizes across all components of individual samples, and scales and shifts components individually (see Figure 4.9, right). So, given a _B × D_ tensor, it normalizes across _d_ and scales/shifts also according to the same. Given a _B × D × H × W_ tensor, it normalizes it across _d,h,w_ and scales/shifts according to the same. 

Contrary to batch normalization, since it processes samples individually, layer normalization behaves the same during training and testing. 

83

---

<!-- Trang 84 -->
# _4.7 Skip connections_ 

Another technique that mitigates the vanishing gradient and allows the training of deep architectures are **<u>skip connections</u>** [Long et al., 2014; Ronneberger et al., 2015]. They are not layers per se, but an architectural design in which outputs of some layers are transported as-is to other layers further in the model, bypassing processing in between. This unmodified signal can be concatenated or added to the input of the layer the connection branches into (see Figure 4.10). A particular type of skip connections are the **<u>resid</u>** - **<u>ual connections</u>** which combine the signal with a sum, and usually skip only a few layers (see Figure 4.10, right). 

The most desirable property of this design is to ensure that, even in the case of gradient-killing processing at a certain stage, the gradient will still propagate through the skip connections. Residual connections, in particular, allow for the building of deep models with up to several hundred layers, and key models, such as the **<u>residual networks</u>** [He et al., 2015] in computer vision (see § 5.2), and the **<u>Transformers</u>** [Vaswani et al., 2017] in natural language processing (see § 5.3), are entirely composed of blocks of layers with residual connections. 

84

---

<!-- Trang 85 -->
<!-- Start of picture text -->
···<br>f (8)<br>···<br>f (7) ···<br>f (6)<br>+<br>f (6)<br>f (5)<br>f (4)<br>f (5)<br>f (4)<br>f (3)<br>f (4)<br>f (3) +<br>f (3)<br>f (2) f (2)<br>f (2)<br>f (1) f (1)<br>f (1) ··· ···<br>···<br><!-- End of picture text -->

Figure 4.10: _Skip connections, highlighted in red on this figure, transport the signal unchanged across multiple layers. Some architectures (center) that downscale and re-upscale the representation size to operate at multiple scales, have skip connections to feed outputs from the early parts of the network to later layers operating at the same scales [Long et al., 2014; Ronneberger et al., 2015]. The residual connections (right) are a special type of skip connections that sum the original signal to the transformed one, and usually bypass at most a handful of layers [He et al., 2015]._ 

85

---

<!-- Trang 86 -->
Their role can also be to facilitate multi-scale reasoning in models that reduce the signal size before re-expanding it, by connecting layers with compatible sizes, for instance for **<u>semantic seg</u>** - **<u>mentation</u>** (see § 6.4). In the case of residual connections, they may also facilitate learning by simplifying the task to finding a differential improvement instead of a full update. 

86

---

<!-- Trang 87 -->
# _4.8 Attention layers_ 

In many applications, there is a need for an operation able to combine local information at locations far apart in a tensor. For instance, this could be distant details for coherent and realistic **<u>image synthesis</u>** <u>, or words at different positions</u> in a paragraph to make a grammatical or semantic decision in **<u>Natural Language Processing</u>** <u>.</u> 

**<u>Fully connected layers</u>** cannot process largedimension signals, nor signals of variable size, and **<u>convolutional layers</u>** are not able to propagate information quickly. Strategies that aggregate the results of convolutions, for instance, by averaging them over large spatial areas, suffer from mixing multiple signals into a limited number of dimensions. 

**<u>Attention layers</u>** specifically address this problem by computing an attention score for each component of the resulting tensor to each component of the input tensor, without locality constraints, and averaging the features across the full tensor accordingly [Vaswani et al., 2017]. 

Even though they are substantially more complicated than other layers, they have become a standard element in many recent models. They are, in particular, the key building block of **<u>Trans</u>** - 

87

---

<!-- Trang 88 -->
<!-- Start of picture text -->
Q<br>K A<br><!-- End of picture text -->



<!-- Start of picture text -->
Y<br>V A<br><!-- End of picture text -->

_Computes Aq,_ 1 _,...,Aq,N_ **_KV_** _Computes Yq_ 

Figure 4.11: _The attention operator can be interpreted as matching every query Qq with all the keys K_ 1 _,...,KN_ **_KV_** _to get normalized attention scores Aq,_ 1 _,...,Aq,N_ **_KV_** _(left, and Equation 4.1), and then averaging the values V_ 1 _,...,VN_ **_KV_** _with these scores to compute the resulting Yq (right, and Equation 4.2)._ 

**<u>formers</u>** <u>,</u> the dominant architecture for **<u>Large Language Models</u>** <u>. See § 5.3 and § 7.1.</u> 

# _Attention operator_ 

Given 

- a tensor _Q_ of **<u>queries</u>** of size _N_<sup>**Q**</sup> _× D_<sup>**QK**</sup> , 

- a tensor _K_ of **<u>keys</u>** of size _N_<sup>**KV**</sup> _× D_<sup>**QK**</sup> , and 

- a tensor _V_ of **<u>values</u>** of size _N_<sup>**KV**</sup> _× D_<sup>**V**</sup> , 

the **<u>attention operator</u>** computes a tensor 

_Y_ = att( _Q,K,V_ ) 

of dimension _N_<sup>**Q**</sup> _× D_<sup>**V**</sup> . To do so, it first computes for every query index _q_ and every key in- 

88

---

<!-- Trang 89 -->
dex _k_ an attention score _Aq,k_ as the **<u>softargmax</u>** of the dot products between the query _Qq_ and the keys: 



<!-- Start of picture text -->
1<br>exp� √ D QK Qq·Kk �<br>Aq,k  = (4.1)<br>� l exp � √ D 1 QK Qq·Kl � ,<br><!-- End of picture text -->

where the scaling factor _~~√~~ D_ <u>1</u><sup>**QK**keeps the range</sup> of values roughly unchanged even for large _D_<sup>**QK**</sup> . 

Then a retrieved value is computed for each query by averaging the values according to the attention scores (see Figure 4.11): 



<!-- Start of picture text -->
Yq  = � Aq,kVk. (4.2)<br>k<br><!-- End of picture text -->

So if a query _Qn_ matches one key _Km_ far more than all the others, the corresponding attention score _An,m_ will be close to one, and the retrieved value _Yn_ will be the value _Vm_ associated to that key. But, if it matches several keys equally, then _Yn_ will be the average of the associated values. 

This can be implemented as 



<!-- Start of picture text -->
att( Q,K,V  ) = softargmax V.<br>� √ QDK QK T �<br>� �� �<br>A<br><!-- End of picture text -->

89

---

<!-- Trang 90 -->
<!-- Start of picture text -->
Y<br>×<br>A<br>dropout<br>1 / Σ k<br>Masked<br>softargmax M ⊙<br>exp<br>×<br>T<br>Q K V<br><!-- End of picture text -->

Figure 4.12: _The attention operator Y_ = att( _Q,K,V_ ) _computes first an attention matrix A as the per-query softargmax of QK_<sup>T</sup> _, which may be masked by a constant matrix M before the normalization. This attention matrix goes through a dropout layer before being multiplied by V to get the resulting Y . This operator can be made_ **_<u>causal</u>_** _by taking M full of_ 1 _s below the diagonal and zeros above._ 

90

---

<!-- Trang 91 -->
This operator is usually extended in two ways, as depicted in Figure 4.12. First, the attention matrix can be masked by multiplying it before the softargmax normalization by a Boolean matrix _M_ . This allows, for instance, to make the operator **<u>causal</u>** by taking _M_ full of 1s below the diagonal and zero above, preventing _Yq_ from depending on keys and values of indices _k_ greater than _q_ . Second, the attention matrix is processed by a **<u>dropout layer</u>** (see § 4.5) before being multiplied by _V_ , providing the usual benefits during training. 

Since a dot product is computed for every query/key pair, the **<u>computational cost</u>** of the attention operator is quadratic with the sequence length. This happens to be problematic, as some of the applications of these methods require to process sequences of tens of thousands, or more tokens. Multiple attempts have been made at reducing this cost, for instance by combining a dense attention to a local window with a longrange sparse attention [Beltagy et al., 2020], or linearizing the operator to benefit from the associativity of the matrix product and compute the key-value product before multiplying with the queries [Katharopoulos et al., 2020]. 

91

---

<!-- Trang 92 -->
<!-- Start of picture text -->
Y<br>×W O<br>( Y 1  | ··· | YH )<br>attattattattatt<br>×W×W 1 × Q W 2 × Q ×W 3 Q ×W 4 W Q ×H Q W 1 × K W 2 × K W× 3 K ×W 4 W K ×H K W 1 × V W 2 × V ×W 3 V W 4 V H V<br>×H<br>X Q X K X V<br><!-- End of picture text -->

Figure 4.13: _The Multi-head Attention layer applies for each of its h_ = 1 _,...,H heads a parametrized linear transformation to individual elements of the input sequences X_<sup>**_Q_**</sup> _,X_<sup>**_K_**</sup> _,X_<sup>**_V_**</sup> _to get sequences Q,K,V that are processed by the attention operator to compute Yh. These H sequences are concatenated along features, and individual elements are passed through one last linear operator to get the final result sequence Y ._ 

92

---

<!-- Trang 93 -->
# _Multi-head Attention Layer_ 

This parameterless attention operator is the key element in the **<u>Multi</u>** - **<u>Head Attention layer</u>** depicted in Figure 4.13. The structure of this layer is defined by several **<u>hyper</u>** - **<u>parameters</u>** <u>: a num-</u> ber _H_ of heads, and the shapes of three series of _H_ trainable weight matrices 

- _W_<sup>**Q**</sup> of size _H × D × D_<sup>**QK**</sup> , 

- _W_<sup>**K**</sup> of size _H × D × D_<sup>**QK**</sup> , and 

- _W_<sup>**V**</sup> of size _H × D × D_<sup>**V**</sup> , 

to compute respectively the queries, the keys, and the values from the input, and a final weight matrix _W_<sup>**O**</sup> of size _HD_<sup>**V**</sup> _× D_ to aggregate the per-head results. 

It takes as input three sequences 



<!-- Start of picture text -->
• X Q of size  N Q × D ,<br><!-- End of picture text -->

- _X_<sup>**K**</sup> of size _N_<sup>**KV**</sup> _× D_ , and 



<!-- Start of picture text -->
• X V of size  N KV × D ,<br><!-- End of picture text -->

from which it computes, for _h_ = 1 _,...,H_ , **Q K V** _Yh_ = att� _X_ **Q** _Wh_<sup>_,X_</sup> **K** _Wh_<sup>_,X_</sup> **V** _Wh_ � _._ 

These sequences _Y_ 1 _,...,YH_ are concatenated along the feature dimension and each individual element of the resulting sequence is multiplied 

93

---

<!-- Trang 94 -->
by _W_<sup>**O**</sup> to get the final result: 



<!-- Start of picture text -->
Y = ( Y 1  | ··· | YH ) W O .<br><!-- End of picture text -->

As we will see in § 5.3 and in Figure 5.6, this layer is used to build two model sub-structures: **<u>self</u>** - **<u>attention blocks</u>** <u>,</u> in which the three input sequences _X_<sup>**Q**</sup> , _X_<sup>**K**</sup> , and _X_<sup>**V**</sup> are the same, and **<u>cross</u>** - **<u>attention blocks</u>** <u>,</u> where _X_<sup>**K**</sup> and _X_<sup>**V**</sup> are the same. 

It is noteworthy that the attention operator, and consequently the multi-head attention layer when there is no masking, is **<u>invariant</u>** to a permutation of the keys and values, and **<u>equivariant</u>** to a permutation of the queries, as it would permute the resulting tensor similarly. 

94

---

<!-- Trang 95 -->
# _4.9 Token embedding_ 

In many situations, we need to convert discrete tokens into vectors. This can be done with an **<u>em</u>** - **<u>bedding layer</u>** <u>, which consists of a lookup table</u> that directly maps integers to vectors. 

Such a layer is defined by two **<u>hyper</u>** - **<u>parame</u>** - **<u>ters</u>** <u>:</u> the number _N_ of possible token values, and the dimension _D_ of the output vectors, and one trainable _N × D_ weight matrix _M_ . 

Given as input an integer tensor _X_ of dimension _D_ 1 _×···× DK_ and values in _{_ 0 _,...,N −_ 1 _}_ such a layer returns a real-valued tensor _Y_ of dimension _D_ 1 _×···× DK × D_ with 



<!-- Start of picture text -->
∀d 1 ,...,dK,<br>Y  [ d 1 ,...,dK ] =  M [ X [ d 1 ,...,dK ]] .<br><!-- End of picture text -->

95

---

<!-- Trang 96 -->
# _4.10 Positional encoding_ 

While the processing of a **<u>fully connected layer</u>** is specific to both the positions of the features in the input tensor and to the positions of the resulting activations in the output tensor, **<u>con</u>** - **<u>volutional layers</u>** and **<u>Multi</u>** - **<u>Head Attention lay</u>** - **<u>ers</u>** are oblivious to the absolute position in the tensor. This is key to their strong **<u>invariance</u>** and **<u>inductive bias</u>** <u>,</u> which is beneficial for dealing with a stationary signal. 

However, this can be an issue in certain situations where proper processing has to access the absolute positioning. This is the case, for instance, for image synthesis, where the statistics of a scene are not totally stationary, or in natural language processing, where the relative positions of words strongly modulate the meaning of a sentence. 

The standard way of coping with this problem is to add or concatenate to the feature representation, at every position, a **<u>positional encoding</u>** <u>,</u> which is a feature vector that depends on the position in the tensor. This positional encoding can be learned as other layer parameters, or defined analytically. 

For instance, in the original **<u>Transformer</u>** model, 

96

---

<!-- Trang 97 -->
for a series of vectors of dimension _D_ , Vaswani et al. [2017] add an encoding of the sequence index as a series of sines and cosines at various frequencies: 



<!-- Start of picture text -->
pos-enc[ t,d ] =<br> sin t if  d ∈ 2N<br>� T d/D �<br> cos t otherwise,<br> � T ( d− 1) /D �<br>with  T = 10 4 .<br><!-- End of picture text -->

97

---

<!-- Trang 98 -->
# _Chapter 5 Architectures_ 

The field of deep learning has developed over the years for each application domain multiple deep architectures that exhibit good trade-offs with respect to multiple criteria of interest: e.g. ease of training, accuracy of prediction, memory footprint, computational cost, scalability. 

98

---

<!-- Trang 99 -->
# _5.1 Multi-Layer Perceptrons_ 

The simplest deep architecture is the **<u>Multi</u>** - **<u>Layer Perceptron</u>** <u>(</u> **<u>MLP</u>** <u>), which takes the form</u> of a succession of **<u>fully connected layers</u>** separated by **<u>activation functions</u>** <u>.</u> See an example in Figure 5.1. For historical reasons, in such a model, the number of **<u>hidden layers</u>** refers to the number of linear layers, excluding the last one. 

A key theoretical result is the **<u>universal approx</u>** - **<u>imation theorem</u>** [Cybenko, 1989] which states that, if the activation function _σ_ is continuous 



<!-- Start of picture text -->
Y<br>2<br>fully-conn<br>relu<br>10<br>Hidden fully-conn<br>layers<br>relu<br>25<br>fully-conn<br>50<br>X<br><!-- End of picture text -->

Figure 5.1: _This multi-layer perceptron takes as input a one-dimensional tensor of size_ 50 _, is composed of three fully connected layers with outputs of dimensions respectively_ 25 _,_ 10 _, and_ 2 _, the two first followed by ReLU layers._ 

99

---

<!-- Trang 100 -->
and not polynomial, any continuous function _f_ can be approximated arbitrarily well uniformly on a compact domain, which is bounded and contains its boundary, by a model of the form _l_ 2 _◦ σ ◦ l_ 1 where _l_ 1 and _l_ 2 are affine. Such a model is a **<u>MLP</u>** with a single hidden layer, and this result implies that it can approximate anything of practical value. However, this approximation holds if the dimension of the first linear layer’s output can be arbitrarily large. 

In spite of their simplicity, MLPs remain an important tool when the dimension of the signal to be processed is not too large. 

100

---

<!-- Trang 101 -->
# _5.2 Convolutional networks_ 

The standard architecture for **<u>processing images</u>** is a **<u>convolutional network</u>** <u>,</u> or **<u>convnet</u>** <u>,</u> that combines multiple **<u>convolutional layers</u>** <u>, either</u> to reduce the signal size before it can be processed by **<u>fully connected layers</u>** <u>, or to output a</u> 2D signal also of large size. 

## _LeNet-like_ 

The original **<u>LeNet</u>** model for image **<u>classifca</u>** - **<u>tion</u>** [LeCun et al., 1998] combines a series of 2D **<u>convolutional layers</u>** and **<u>max pooling</u>** layers that play the role of feature extractor, with a series of **<u>fully connected layers</u>** which act as a **<u>MLP</u>** and perform the classification per se (see Figure 5.2). 

This architecture was the blueprint for many models that share its structure and are simply larger, such as AlexNet [Krizhevsky et al., 2012] or the VGG family [Simonyan and Zisserman, 2014]. 

## _Residual networks_ 

Standard convolutional neural networks that follow the architecture of the LeNet family are not easily extended to deep architectures and suffer 

101

---

<!-- Trang 102 -->
<!-- Start of picture text -->
P ˆ( Y  )<br>10<br>fully-conn<br>Classifier relu<br>200<br>fully-conn<br>256<br>reshape<br>relu<br>64 × 2 × 2<br>maxpool k =2<br>64 × 4 × 4<br>conv-2d<br>Feature k =5<br>extractor<br>relu<br>32 × 8 × 8<br>maxpool k =3<br>32 × 24 × 24<br>conv-2d<br>k =5<br>1 × 28 × 28<br>X<br><!-- End of picture text -->

Figure 5.2: _Example of a small_ **_<u>LeNet</u>_** _-like network for classifying_ 28 _×_ 28 _grayscale images of handwritten digits [LeCun et al., 1998]. Its first half is convolutional, and alternates convolutional layers per se and max pooling layers, reducing the signal dimension from_ 28 _×_ 28 _scalars to_ 256 _. Its second half processes this_ 256 _-dimensional feature vector through a one hidden layer perceptron to compute_ 10 _logit scores corresponding to the ten possible digits._ 

102

---

<!-- Trang 103 -->
<!-- Start of picture text -->
Y<br>C × H × W<br>relu<br>+<br>batchnorm<br>C × H × W<br>conv-2d<br>k =1<br>relu<br>batchnorm<br>conv-2d<br>k =3  p =1<br>relu<br>batchnorm<br>C 2 × H × W<br>conv-2d<br>k =1<br>C × H × W<br>X<br><!-- End of picture text -->

Figure 5.3: _A residual block._ 

from the vanishing gradient problem. The **<u>resid</u>** - **<u>ual networks</u>** <u>, or ResNets, proposed by He et al.</u> [2015] explicitly address the issue of the vanishing gradient with **<u>residual connections</u>** (see § 4.7), which allow hundreds of layers. They have become standard architectures for computer vision applications, and exist in multiple versions depending on the number of layers. We are going to look in detail at the architecture of the **<u>ResNet</u>** - **<u>50</u>** for classification. 

103

---

<!-- Trang 104 -->
<!-- Start of picture text -->
Y<br>relu 4 SC × H S × W S<br>+<br>batchnorm batchnorm<br>conv-2d conv-2d 4 SC × H S × W S<br>k =1  s = S k =1<br>relu<br>batchnorm<br>conv-2d CS × H S × W S<br>k =3  s = S p =1<br>relu<br>batchnorm<br>CS × H × W<br>conv-2d<br>k =1<br>C × H × W<br>X<br><!-- End of picture text -->

Figure 5.4: _A downscaling residual block. It admits a hyper-parameter S, the stride of the first convolution layer, which modulates the reduction of the tensor size._ 

As other ResNets, it is composed of a series of **<u>residual blocks</u>** <u>, each combining several</u> **<u>convo</u>** - **<u>lutional layers</u>** <u>,</u> **<u>batch norm</u>** layers, and ReLU layers, wrapped in a residual connection. Such a block is pictured in Figure 5.3. 

A key requirement for high performance with real images is to propagate a signal with a large number of channels, to allow for a rich repre- 

104

---

<!-- Trang 105 -->
<!-- Start of picture text -->
P ˆ( Y  )<br>1000<br>fully-conn<br>2048<br>reshape<br>2048 × 1 × 1<br>avgpool k =7<br>resblock<br>× 2<br>2048 × 7 × 7<br>dresblock<br>S =2<br>resblock<br>× 5<br>1024 × 14 × 14<br>dresblock<br>S =2<br>resblock<br>× 3<br>512 × 28 × 28<br>dresblock<br>S =2<br>resblock<br>× 2<br>256 × 56 × 56<br>dresblock<br>S =1<br>64 × 56 × 56<br>maxpool<br>k =3  s =2  p =1<br>relu<br>batchnorm<br>64 × 112 × 112<br>conv-2d<br>k =7  s =2  p =3<br>3 × 224 × 224<br>X<br><!-- End of picture text -->

Figure 5.5: _Structure of the ResNet-50 [He et al., 2015]._ 

105

---

<!-- Trang 106 -->
sentation. However, the parameter count of a convolutional layer, and its computational cost, are quadratic with the number of channels. This residual block mitigates this problem by first reducing the number of channels with a 1 _×_ 1 convolution, then operating spatially with a 3 _×_ 3 convolution on this reduced number of channels, and then upscaling the number of channels, again with a 1 _×_ 1 convolution. 

The network reduces the dimensionality of the signal to finally compute the logits for the classification. This is done thanks to an architecture composed of several sections, each starting with a **<u>downscaling residual block</u>** that halves the height and width of the signal, and doubles the number of channels, followed by a series of residual blocks. Such a downscaling residual block has a structure similar to a standard residual block, except that it requires a residual connection that changes the tensor shape. This is achieved with a 1 _×_ 1 convolution with a stride of two (see Figure 5.4). 

The overall structure of the ResNet-50 is presented in Figure 5.5. It starts with a 7 _×_ 7 convolutional layer that converts the three-channel input image to a 64-channel image of half the size, followed by four sections of residual blocks. Sur- 

106

---

<!-- Trang 107 -->
prisingly, in the first section, there is no downscaling, only an increase of the number of channels by a factor of 4. The output of the last residual block is 2048 _×_ 7 _×_ 7, which is converted to a vector of dimension 2048 by an average pooling of kernel size 7 _×_ 7, and then processed through a fully-connected layer to get the final logits, here for 1000 classes. 

107

---

<!-- Trang 108 -->
# _5.3 Attention models_ 

As stated in § 4.8, many applications, particularly from natural language processing, benefit greatly from models that include attention mechanisms. The architecture of choice for such tasks, which has been instrumental in recent advances in deep learning, is the **<u>Transformer</u>** proposed by Vaswani et al. [2017]. 

## _Transformer_ 

The original Transformer, pictured in Figure 5.7, was designed for sequence-to-sequence translation. It combines an encoder that processes the input sequence to get a refined representation, and an autoregressive decoder that generates each token of the result sequence, given the encoder’s representation of the input sequence and the output tokens generated so far. 

As the residual convolutional networks of § 5.2, both the encoder and the decoder of the Transformer are sequences of compounded blocks built with residual connections. 

• The **<u>feed</u>** - **<u>forward block</u>** <u>, pictured at the top of</u> Figure 5.6 is a one hidden layer **<u>MLP</u>** <u>, preceded</u> by a **<u>layer normalization</u>** <u>. It can update represen-</u> tations at every position separately. 

108

---

<!-- Trang 109 -->
<!-- Start of picture text -->
Y<br>+<br>dropout<br>fully-conn<br>gelu<br>fully-conn<br>layernorm<br>X QKV<br>Y Y<br>+ +<br>mha mha<br>Q K V Q K V<br>layernorm layernorm<br>X QKV X Q X KV<br><!-- End of picture text -->

Figure 5.6: **_<u>Feed</u>_** _-_ **_<u>forward block (top)</u>_** _<u>,</u>_ **_<u>self</u>_** _-_ **_<u>attention block</u>_** _(bottom left) and_ **_<u>cross</u>_** _-_ **_<u>attention block</u>_** _(bottom right). These specific structures proposed by Radford et al. [2018] differ slightly from the original architecture of Vaswani et al. [2017], in particular by having the layer normalization first in the residual blocks._ 

109

---

<!-- Trang 110 -->
<!-- Start of picture text -->
P ˆ( Y 1) ,...,P ˆ( YS | Ys<S )<br>S × V<br>fully-conn<br>S × D<br>ffw<br>cross-att<br>Decoder Q KV<br>causal<br>self-att ×N<br>pos-enc +<br>S × D<br>embed<br>S<br>0 ,Y 1 ,...,YS− 1<br>Z 1 ,...,ZT<br>T × D<br>ffw<br>self-att<br>Encoder ×N<br>pos-enc +<br>T × D<br>embed<br>T<br>X 1 ,...,XT<br><!-- End of picture text -->



<!-- Start of picture text -->
Figure 5.7: Original encoder-decoder Transformer<br>model for sequence-to-sequence translation [Vaswani<br>et al., 2017].<br><!-- End of picture text -->

110

---

<!-- Trang 111 -->
• The **<u>self</u>** - **<u>attention block</u>** <u>, pictured on the bot-</u> tom left of Figure 5.6, is a **<u>Multi</u>** - **<u>Head Attention layer</u>** (see § 4.8), that recombines information globally, allowing any position to collect information from any other positions, preceded by a **<u>layer normalization</u>** <u>.</u> This block can be made **<u>causal</u>** by using an adequate mask in the attention layer, as described in § 4.8 

- The **<u>cross</u>** - **<u>attention block</u>** <u>, pictured on the bot-</u> 

- tom right of Figure 5.6, is similar except that it takes as input two sequences, one to compute the queries and one to compute the keys and values. 

The encoder of the Transformer (see Figure 5.7, bottom), recodes the input sequence of discrete tokens _X_ 1 _,...XT_ with an **<u>embedding layer</u>** (see § 4.9), and adds a **<u>positional encoding</u>** (see § 4.10), before processing it with several selfattention blocks to generate a refined representation _Z_ 1 _,...,ZT_ . 

The decoder (see Figure 5.7, top), takes as input the sequence _Y_ 1 _,...,YS−_ 1 of result tokens produced so far, similarly recodes them through an embedding layer, adds a positional encoding, and processes it through alternating **<u>causal</u>** selfattention blocks and cross-attention blocks to 

111

---

<!-- Trang 112 -->
<!-- Start of picture text -->
P ˆ( X 1) ,...,P ˆ( XT | Xt<T  )<br>T × V<br>fully-conn<br>T × D<br>ffw<br>causal<br>self-att ×N<br>pos-enc +<br>T × D<br>embed<br>T<br>0 ,X 1 ,...,XT − 1<br><!-- End of picture text -->



<!-- Start of picture text -->
Figure 5.8:  GPT model [Radford et al., 2018].<br><!-- End of picture text -->

produce the logits predicting the next tokens. These cross-attention blocks compute their keys and values from the encoder’s result representation _Z_ 1 _,...,ZT_ , which allows the resulting sequence to be a function of the original sequence _X_ 1 _,...,XT_ . 

As we saw in § 3.2 being **<u>causal</u>** ensures that such a model can be trained by minimizing the cross-entropy summed across the full sequence. 

_Generative Pre-trained Transformer_ 

The **<u>Generative Pre</u>** - **<u>trained Transformer</u>** <u>(</u> **<u>GPT</u>** <u>)</u> [Radford et al., 2018, 2019], pictured in Figure 5.8 

112

---

<!-- Trang 113 -->
is a pure autoregressive model that consists of a succession of causal self-attention blocks, hence a causal version of the original Transformer encoder. 

This class of models scales extremely well, up to hundreds of billions of trainable parameters [Brown et al., 2020]. We will come back to their use for text generation in § 7.1. 

# _Vision Transformer_ 

Transformers have been put to use for image classification with the **<u>Vision Transformer</u>** <u>(</u> **<u>ViT</u>** <u>)</u> model [Dosovitskiy et al., 2020] (see Figure 5.9). 

It splits the three-channel input image into _M_ patches of resolution _P × P_ , which are then flattened to create a sequence of vectors _X_ 1 _,...,XM_ of shape _M ×_ 3 _P_<sup>2</sup> . This sequence is multiplied by a trainable matrix _W_<sup>**E**</sup> of shape 3 _P_<sup>2</sup> _× D_ to map it to an _M × D_ sequence, to which is concatenated one trainable vector _E_ 0. The resulting ( _M_ +1) _× D_ sequence _E_ 0 _,...,EM_ is then processed through multiple self-attention blocks. See § 5.3 and Figure 5.6. 

The first element _Z_ 0 in the resultant sequence, which corresponds to _E_ 0 and is not associated with any part of the image, is finally processed 

113

---

<!-- Trang 114 -->
<!-- Start of picture text -->
P ˆ( Y  )<br>C<br>fully-conn<br>gelu<br>MLP<br>readout fully-conn<br>gelu<br>fully-conn<br>D<br>Z 0 ,Z 1 ,...,ZM<br>( M  +1) × D<br>ffw<br>self-att<br>×N<br>pos-enc +<br>( M  +1) × D<br>E 0 ,E 1 ,...,EM<br>E 0 ×W E<br>Image<br>encoder<br>M × 3 P 2<br>X 1 ,...,XM<br><!-- End of picture text -->



<!-- Start of picture text -->
Figure 5.9: Vision Transformer model [Dosovitskiy<br>et al., 2020].<br><!-- End of picture text -->

114

---

<!-- Trang 115 -->
by a two-hidden-layer MLP to get the final _C_ logits. Such a token, added for a readout of a class prediction, was introduced by Devlin et al. [2018] in the BERT model and is referred to as a **<u>CLS token</u>** <u>.</u> 

115

---

<!-- Trang 116 -->
PART III
APPLICATIONS
116

---

<!-- Trang 117 -->
# _Chapter 6 Prediction_ 

A first category of applications, such as face recognition, sentiment analysis, object detection, or speech recognition, requires predicting an unknown value from an available signal. 

117

---

<!-- Trang 118 -->
# _6.1 Image denoising_ 

A direct application of deep models to image processing is to recover from degradation by utilizing the redundancy in the statistical structure of images. The petals of a sunflower in a grayscale picture can be colored with high confidence, and the texture of a geometric shape such as a table on a low-light, grainy picture can be corrected by averaging it over a large area likely to be uniform. 

A **<u>denoising autoencoder</u>** is a model that takes a degraded signal _X_<sup>˜</sup> as input and computes an estimate of the original signal _X_ . For images, it is a convolutional network that may integrate skip-connections, in particular to combine representations at the same resolution obtained early and late in the model, as well as attention layers to facilitate taking into account elements that are far away from each other. 

Such a model is trained by collecting a large number of clean samples paired with their degraded inputs. The latter can be captured in degraded conditions, such as low-light or inadequate focus, or generated algorithmically, for instance, by converting the clean sample to grayscale, reducing its size, or aggressively compressing it 

118

---

<!-- Trang 119 -->
with a lossy compression method. 

The standard training procedure for denoising autoencoders uses the MSE loss summed across all pixels, in which case the model aims at computing the best average clean picture, given the degraded one, that is E[ _X | X_<sup>˜</sup> ]. This quantity may be problematic when _X_ is not completely determined by _X_<sup>˜</sup> , in which case some parts of the generated signal may be an unrealistic, blurry average. 

119

---

<!-- Trang 120 -->
# _6.2 Image classification_ 

Image **<u>classifcation</u>** is the simplest strategy for extracting semantics from an image and consists of predicting a class from a finite, predefined number of classes, given an input image. 

The standard models for this task are convolutional networks, such as ResNets (see § 5.2), and attention-based models such as ViT (see § 5.3). These models generate a vector of logits with as many dimensions as there are classes. 

The training procedure simply minimizes the cross-entropy loss (see § 3.1). Usually, performance can be improved with **<u>data augmenta</u>** - **<u>tion</u>** <u>, which consists of modifying the training</u> samples with hand-designed random transformations that do not change the semantic content of the image, such as cropping, scaling, mirroring, or color changes. 

120

---

<!-- Trang 121 -->
# _6.3 Object detection_ 

A more complex task for image understanding is **<u>object detection</u>** <u>, in which the objective is, given</u> an input image, to predict the classes and positions of objects of interest. 

An object position is formalized as the four coordinates ( _x_ 1 _,y_ 1 _,x_ 2 _,y_ 2) of a rectangular bounding box, and the ground truth associated with each training image is a list of such bounding boxes, each labeled with the class of the object contained therein. 

The standard approach to solve this task, for instance, by the **<u>Single Shot Detector</u>** <u>(</u> **<u>SSD</u>** <u>)</u> [Liu et al., 2015]), is to use a convolutional neural network that produces a sequence of image representations _Zs_ of size _Ds × Hs × Ws, s_ = 1 _,...,S_ , with decreasing spatial resolution _Hs × Ws_ down to 1 _×_ 1 for _s_ = _S_ (see Figure 6.1). Each of these tensors covers the input image in full, so the _h,w_ indices correspond to a partitioning of the image lattice into regular squares that gets coarser when _s_ increases. 

As seen in § 4.2, and illustrated in Figure 4.4, due to the succession of **<u>convolutional layers</u>** <u>, a</u> feature vector ( _Zs_ [0 _,h,w_ ] _,...,Zs_ [ _Ds −_ 1 _,h,w_ ]) is a descriptor of an area of the image, called its 

121

---

<!-- Trang 122 -->
<!-- Start of picture text -->
X<br>Z 1<br>Z 2<br>ZS− 1<br>ZS<br>...<br>...<br><!-- End of picture text -->

Figure 6.1: _A convolutional object detector processes the input image to generate a sequence of representations of decreasing resolutions. It computes for every h,w, at every scale s, a pre-defined number of bounding boxes whose centers are in the image area corresponding to that cell, and whose sizes are such that they fit in its receptive field. Each prediction takes the form of the estimates_ (ˆ _x_ 1 _,x_ ˆ2 _,_ ˆ _y_ 1 _,_ ˆ _y_ 2) _, represented by the red boxes above, and a vector of C_ +1 _logits for the C classes of interest, and an additional “no object” class._ 

122

---

<!-- Trang 123 -->
Figure 6.2: _Examples of object detection with the SingleShot Detector [Liu et al., 2015]._ 

123

> **[Chữ trong hình 1]**
>
> cup: 0.98
> dining table: 0.86
> bowl: 0.81
> sandwich: 0.99
> bowl: 0.97
> bowl: 0.98

> **[Chữ trong hình 2]**
>
> person: 0.98

> **[Chữ trong hình 3]**
>
> umbrella = 0.66
> person:10.89m: 0.93
> car: 0.96
> car: 0.93

---

<!-- Trang 124 -->
**<u>receptive f</u>** i **<u>eld</u>** <u>, that is larger than this square but</u> centered on it. This results in a non-ambiguous matching of any bounding box ( _x_ 1 _,x_ 2 _,y_ 1 _,y_ 2) to a _s,h,w_ , determined respectively by max( _x_ 2 _− x_ 1 _,y_ 2 _− y_ 1),<sup>_<u>y</u>_</sup><sup><u>1+</u></sup> 2<sup>_<u>y</u>_</sup><sup><u>2</u></sup> , and<sup>_<u>x</u>_</sup><sup><u>1+</u></sup> 2<sup>_<u>x</u>_</sup><sup><u>2</u></sup> . 

Detection is achieved by adding _S_ convolutional layers, each processing a _Zs_ and computing, for every tensor indices _h,w_ , the coordinates of a bounding box and the associated logits. If there are _C_ object classes, there are _C_ +1 logits, the additional one standing for “no object.” Hence, each additional convolution layer has 4+ _C_ +1 output channels. The SSD algorithm in particular generates several bounding boxes per _s,h,w_ , each dedicated to a hard-coded range of aspect ratios. 

Training sets for object detection are costly to create, since the labeling with bounding boxes requires a slow human intervention. To mitigate this issue, the standard approach is to **<u>f</u>** i **<u>ne</u>** - **<u>tune</u>** a convolutional model that has been **<u>pre</u>** - **<u>trained</u>** on a large classification dataset such as VGG-16 for the original SSD, and to replace its final fullyconnected layers with additional convolutional ones. Surprisingly, models trained for classification only learn feature representations that can be repurposed for object detection, even though 

124

---

<!-- Trang 125 -->
that task involves the regression of geometric quantities. 

During training, every ground-truth bounding box is associated with its _s,h,w_ , and induces a loss term composed of a cross-entropy loss for the logits, and a regression loss such as MSE for the bounding box coordinates. Every other _s,h,w_ free of bounding-box match induces a cross-entropy only penalty to predict the class “no object”. 

125

---

<!-- Trang 126 -->
# _6.4 Semantic segmentation_ 

The finest-grain prediction task for image understanding is **<u>semantic segmentation</u>** <u>, which con-</u> sists of predicting, for each pixel, the class of the object to which it belongs. This can be achieved with a standard convolutional neural network that outputs a convolutional map with as many channels as classes, carrying the estimated logits for every pixel. 

While a standard residual network, for instance, can generate a dense output of the same resolution as its input, as for object detection, this task requires operating at multiple scales. This is necessary so that any object, or sufficiently informative sub-part, regardless of its size, is captured somewhere in the model by the feature representation at a single tensor position. Hence, standard architectures for this task downscale the image with a series of **<u>convolutional layers</u>** to increase the receptive field of the activations, and re-upscale it with a series of **<u>transposed con</u>** - **<u>volutional layers</u>** <u>,</u> or other upscaling methods such as bilinear interpolation, to make the prediction at high resolution. 

However, a strict downscaling-upscaling architecture does not allow for operating at a fine 

126

---

<!-- Trang 127 -->
Figure 6.3: _Semantic segmentation results with the Pyramid Scene Parsing Network [Zhao et al., 2016]._ 

grain when making the final prediction, since all the signal has been transmitted through a lowresolution representation at some point. Models that apply such downscaling-upscaling serially mitigate these issues with **<u>skip connections</u>** from layers at a certain resolution, before downscaling, to layers at the same resolution, after upscaling [Long et al., 2014; Ronneberger et al., 2015]. Models that do it in parallel, after a convolutional 

127

> **[Chữ trong hình 1]**
>
> 大熊·金·火手

---

<!-- Trang 128 -->
backbone, concatenate the resulting multi-scale representation after upscaling, before making the final per-pixel prediction [Zhao et al., 2016]. 

Training is achieved with a standard crossentropy summed over all the pixels. As for object detection, training can start from a **<u>network pre</u>** - **<u>trained</u>** on a large-scale image classification dataset to compensate for the limited availability of segmentation ground truth. 

128

---

<!-- Trang 129 -->
# _6.5 Speech recognition_ 

**<u>Speech recognition</u>** consists of converting a sound sample into a sequence of words. There have been plenty of approaches to this problem historically, but a conceptually simple and recent one proposed by Radford et al. [2022] consists of casting it as a sequence-to-sequence translation and then solving it with a standard attentionbased **<u>Transformer</u>** <u>, as described in § 5.3.</u> 

Their model first converts the sound signal into a spectrogram, which is a one-dimensional series _T × D_ , that encodes at every time step a vector of energies in _D_ frequency bands. The associated text is encoded with the **<u>BPE tokenizer</u>** (see § 3.2). 

The spectrogram is processed through a few 1D **<u>convolutional layers</u>** <u>, and the resulting rep-</u> resentation is fed into the encoder of the Transformer. The decoder directly generates a discrete sequence of tokens, that correspond to one of the possible tasks considered during training. Multiple objectives are considered: transcription of English or non-English text, translation from any language to English, or detection of nonspeech sequences, such as background music or ambient noise. 

129

---

<!-- Trang 130 -->
This approach allows leveraging extremely large datasets that combine multiple types of sound sources with diverse ground truths. 

It is noteworthy that even though the ultimate goal of this approach is to produce a translation as deterministic as possible given the input signal, it is formally the sampling of a text distribution conditioned on a sound sample, hence a synthesis process. The decoder is, in fact, extremely similar to the generative model of § 7.1. 

130

---

<!-- Trang 131 -->
# _6.6 Text-image representations_ 

A powerful approach to image understanding consists of learning consistent image and text representations, such that an image, or a textual description of it, would be mapped to the same feature vector. 

The **<u>Contrastive Language</u>** - **<u>Image Pre</u>** - **<u>training</u>** <u>(</u> **<u>CLIP</u>** <u>)</u> proposed by Radford et al. [2021] combines an image encoder _f_ , which is a **<u>ViT</u>** <u>, and</u> a text encoder _g_ , which is a **<u>GPT</u>** <u>.</u> See § 5.3 for both. 

To repurpose a GPT as a text encoder, instead of a standard autoregressive model, they add an “end of sentence” token to the input sequence, and use the representation of this token in the last layer as the embedding. Its dimension is between 512 and 1024, depending on the configuration. 

Those two models are trained from scratch using a dataset of 400 million image-text pairs ( _ik,tk_ ) collected from the internet. The training procedure follows the standard mini-batch stochastic gradient descent approach but relies on a **<u>con</u>** - **<u>trastive loss</u>** <u>. The embeddings are computed for</u> every image and every text of the _N_ pairs in the mini-batch, and a cosine similarity measure is computed not only between text and image em- 

131

---

<!-- Trang 132 -->
beddings from each pair, but also across pairs, resulting in an _N × N_ matrix of similarity scores: _lm,n_ = _f_ ( _im_ ) _· g_ ( _tn_ ) _, m_ = 1 _,...,N,n_ = 1 _,...,N._ 

The model is trained with cross-entropy so that, _∀n_ the values _l_ 1 _,n,...,lN,n_ interpreted as logit scores predict _n_ , and similarly for _ln,_ 1 _,...,ln,N_ . This means that _∀n,m,_ s.t. _n̸_ = _m_ the similarity _ln,n_ is unambiguously greater than both _ln,m_ and _lm,n_ . 

When it has been trained, this model can be used to do **<u>zero</u>** - **<u>shot prediction</u>** <u>, that is, classifying a</u> signal in the absence of training examples by defining a series of candidate classes with text descriptions, and computing the similarity of the embedding of an image with the embedding of each of those descriptions (see Figure 6.4). 

Additionally, since the textual descriptions are often detailed, such a model has to capture a richer representation of images and pick up cues beyond what is necessary for instance for classification. This translates to excellent performance on challenging datasets such as ImageNet Adversarial [Hendrycks et al., 2019] which was specifically designed to degrade or erase cues on which standard predictors rely. 

132

---

<!-- Trang 133 -->
Figure 6.4: _The CLIP text-image embedding [Radford et al., 2021] allows for zero-shot prediction by predicting which class description embedding is the most consistent with the image embedding._ 

133

> **[Chữ trong hình 1]**
>
> Facial Emotion Recognition 2013 (FER2013)
> correct label: angry
> correct rank: 5/7 correct probability: 8.16%
> a photo of a happy looking face.
> a photo of a neutral looking face.
> a photo of a surprised looking face.
> a photo of a fearful looking face.
> a photo of a angry looking face.
> 0 20 40 60 80 100
> RESISC45
> correct label: roundabout correct rank: 1/45 correct probability: 96.39%
> satellite imagery of roundabout.
> satellite imagery of intersection.
> satellite imagery of church.
> satellite imagery of medium residential.
> satellite imagery of chaparral.
> 0 20 40 60 80 100
> UCF101
> correct label: Volleyball Spiking correct rank: 1/101 correct probability: 99.30%
> a photo of a person volleyball spiking.
> a photo of a person jump rope.
> a photo of a person long jump.
> a photo of a person soccer penalty.
> a photo of a person table tennis shot.
> 0 20 40 60 80 100

---

<!-- Trang 134 -->
# _6.7 Reinforcement learning_ 

Many problems, such as strategy games or robotic control, can be formalized with a discretetime state process _St_ and reward process _Rt_ that can be modulated by choosing actions _At_ . If _St_ is **<u>Markovian</u>** <u>, meaning that it carries alone</u> as much information about the future as all the past states until that instant, such an object is a **<u>Markovian Decision Process</u>** <u>(</u> **<u>MDP</u>** <u>).</u> 

Given an MDP, the objective is classically to find a **<u>policy</u>** _π_ such that _At_ = _π_ ( _St_ ) maximizes the expectation of the **<u>return</u>** <u>, which is an accumu-</u> lated discounted reward: 



<!-- Start of picture text -->
E γ t Rt <br> � t≥ 0  ,<br><!-- End of picture text -->

for a discount factor 0 _< γ <_ 1. 

This is the standard setup of **<u>Reinforcement Learning</u>** <u>(</u> **<u>RL</u>** <u>), and it can be worked out by intro-</u> ducing the optimal state-action value function _Q_ ( _s,a_ ) which is the expected return if we execute action _a_ in state _s_ , and then follow the **<u>opti</u>** - **<u>mal policy</u>** <u>. It provides a means to compute the</u> optimal policy as _π_ ( _s_ ) = argmax _a Q_ ( _s,a_ ), and, thanks to the Markovian assumption, it verifies 

134

---

<!-- Trang 135 -->
# the **<u>Bellman equation</u>** <u>:</u> 



<!-- Start of picture text -->
Q ( s,a ) = (6.1)<br>E Rt  + γ max Q ( St +1 ,a ′ ) ,<br>� a ′ ���� St  =  s,At  =  a �<br><!-- End of picture text -->

from which we can design a procedure to train a parametric model _Q_ ( _·, ·_ ; _w_ ). 

To apply this framework to play classical Atari video games, Mnih et al. [2015] use for _St_ the concatenation of the frame at time _t_ and the three that precede, so that the Markovian assumption is reasonable, and use for _Q_ a model dubbed the **<u>Deep Q</u>** - **<u>Network</u>** <u>(</u> **<u>DQN</u>** <u>), composed of two con-</u> volutional layers and one fully connected layer with one output value per action, following the classical structure of a LeNet (see § 5.2). 

Training is achieved by alternatively playing and recording episodes, and building mini-batches of tuples ( _sn,an,rn,s_<sup>_′_</sup> _n_ ) _∼_ ( _St,At,Rt,St_ +1) taken across stored episodes and time steps, and minimizing 



<!-- Start of picture text -->
N<br>ℒ ( w ) = N 1 �( Q ( sn,an ; w ) − yn ) 2 (6.2)<br>n =1<br><!-- End of picture text -->

with one iteration of SGD, where _yn_ = _rn_ if this tuple is the end of the episode, and _yn_ = _rn_ + _γ_ max _a Q_ ( _s_<sup>_′_</sup> _n,a_ ; ¯ _w_ ) otherwise. 

135

---

<!-- Trang 136 -->
<!-- Start of picture text -->
Value<br><!-- End of picture text -->





<!-- Start of picture text -->
Frame number<br><!-- End of picture text -->

Figure 6.5: _This graph shows the evolution of the state value V_ ( _St_ ) = max _a Q_ ( _St,a_ ) _during a game of Breakout. The spikes at time points (1) and (2) correspond to clearing a brick, at time point (3) it is about to break through to the top line, and at (4) it does, which ensures a high future reward [Mnih et al., 2015]._ 

Here _w_ ¯ is a constant copy of _w_ , i.e. the gradient does not propagate through it to _w_ . This is necessary since the target value in Equation 6.1 is the expectation of _yn_ , while it is _yn_ itself which is used in Equation 6.2. Fixing _w_ in _yn_ results in a better approximation of the desirable gradient. 

A key issue is the policy used to collect episodes. Mnih et al. [2015] simply use the _ϵ_ -greedy strategy, which consists of taking an action completely at random with probability _ϵ_ , and the optimal action argmax _a Q_ ( _s,a_ ) otherwise. Injecting a bit of randomness is necessary to favor 

136

> **[Chữ trong hình 1]**
>
> 1 052 S I 2 05b S I 3 065 S I 4 072 S I 25 1 2 3 4 1 2 19 18 17 16 15 5 10 15 20 25 30 35 40 45 50 55 60 65 70 75 80 85 90 95 100 105 110 115 120

---

<!-- Trang 137 -->
exploration. 

Training is done with ten million frames corresponding to a bit less than eight days of gameplay. The trained network computes accurate estimates of the state values (see Figure 6.5), and reaches human performance on a majority of the 49 games used in the experimental validation. 

137

---

<!-- Trang 138 -->
# _Chapter 7 Synthesis_ 

A second category of applications distinct from prediction is synthesis. It consists of fitting a density model to training samples and providing means to sample from this model. 

138

---

<!-- Trang 139 -->
# _7.1 Text generation_ 

The standard approach to **<u>text synthesis</u>** is to use an attention-based, **<u>autoregressive model</u>** <u>. A</u> very successful model proposed by Radford et al. [2018], is the **<u>GPT</u>** which we described in § 5.3. 

This architecture has been used for very large models, such as OpenAI’s 175-billion-parameter GPT-3 [Brown et al., 2020]. It is composed of 96 self-attention blocks, each with 96 heads, and processes tokens of dimension 12,288, with a hidden dimension of 49,512 in the MLPs of the attention blocks. 

When such a model is trained on a very large dataset, it results in a **<u>Large Language Model</u>** <u>(</u> **<u>LLM</u>** <u>), which exhibits extremely powerful prop-</u> erties. Besides the syntactic and grammatical structure of the language, it has to integrate very diverse knowledge, e.g. to predict the word following “The capital of Japan is”, “if water is heated to 100 Celsius degrees it turns into”, or “because her puppy was sick, Jane was”. 

This results in particular in the ability to solve **<u>few</u>** - **<u>shot prediction</u>** <u>,</u> where only a handful of training examples are available, as illustrated in Figure 7.1. More surprisingly, when given a carefully crafted **<u>prompt</u>** <u>,</u> it can exhibit abil- 

139

---

<!-- Trang 140 -->
I: I love apples, O: positive, I: music is my passion, O: positive, I: my job is boring, O: negative, I: frozen pizzas are awesome, O: **positive,** 

I: I love apples, O: positive, I: music is my passion, O: positive, I: my job is boring, O: negative, I: frozen pizzas taste like cardboard, O: **negative,** 

I: water boils at 100 degrees, O: physics, I: the square root of two is irrational, O: mathematics, I: the set of prime numbers is infinite, O: mathematics, I: gravity is proportional to the mass, O: **physics,** 

I: water boils at 100 degrees, O: physics, I: the square root of two is irrational, O: mathematics, I: the set of prime numbers is infinite, O: mathematics, I: squares are rectangles, O: **mathematics,** 

Figure 7.1: _Examples of few-shot prediction with a 120 million parameter GPT model from Hugging Face. In each example, the beginning of the sentence was given as a_ **_<u>prompt</u>_** _<u>, and the model generated the part in bold.</u>_ 

ities for question answering, problem solving, and **<u>chain</u>** - **<u>of</u>** - **<u>thought</u>** that appear eerily close to high-level reasoning [Chowdhery et al., 2022; Bubeck et al., 2023]. 

Due to these remarkable capabilities, these models are sometimes called **<u>foundation models</u>** [Bommasani et al., 2021]. 

However, even though it integrates a very large body of knowledge, such a model may be inad- 

140

---

<!-- Trang 141 -->
equate for practical applications, in particular when interacting with human users. In many situations, one needs responses that follow the statistics of a helpful dialog with an assistant. This differs from the statistics of available large training sets, which combine novels, encyclopedias, forum messages, and blog posts. 

This discrepancy is addressed by **<u>f</u>** i **<u>ne</u>** - **<u>tuning</u>** such a language model (see § 3.6). The current dominant strategy is **<u>Reinforcement Learning from Human Feedback</u>** <u>(</u> **<u>RLHF</u>** <u>)</u> [Ouyang et al., 2022], which consists of creating small labeled training sets by asking users to either write responses or provide ratings of generated responses. The former can be used as-is to finetune the language model, and the latter can be used to train a reward network that predicts the rating and use it as a target to fine-tune the language model with a standard **<u>Reinforcement Learning</u>** approach. 

141

---

<!-- Trang 142 -->
# _7.2 Image generation_ 

Multiple deep methods have been developed to model and sample from a high-dimensional density. A powerful approach for **<u>image synthesis</u>** relies on inverting a diffusion process. Such a generative model is referred to, somehow incorrectly, as a **<u>diffusion model</u>** <u>.</u> 

The principle consists of defining analytically a process that gradually degrades any sample, and consequently transforms the complex and unknown density of the data into a simple and well-known density such as a normal, and training a deep architecture to invert this degradation process [Ho et al., 2020]. 

Given a fixed _T_ , the diffusion process defines a probability distribution over series of _T_ +1 images as follows: sample _x_ 0 uniformly from the dataset, and then sequentially sample _xt_ +1 _∼ p_ ( _xt_ +1 _| xt_ ) _,t_ = 0 _,...,T −_ 1, where the conditional distribution _p_ is defined analytically and such that it gradually erases the structure that was in _x_ 0. The setup should degrade the signal so much that the distribution _p_ ( _xT_ ) has a known analytical form which can be sampled. 

For instance, Ho et al. [2020] normalize the data to have a mean of 0 and a variance of 1, and their 

142

---

<!-- Trang 143 -->
> **[LỖI OCR TRANG 143]**: chưa xử lý được, hãy chạy lại script.

---

<!-- Trang 144 -->
diffusion process consists of adding a bit of white noise and re-normalizing the variance to 1. This process exponentially reduces the importance of _x_ 0, and _xt_ ’s density can rapidly be approximated with a normal. 

The denoiser _f_ is a deep architecture that should model and allow sampling from _f_ ( _xt−_ 1 _,xt,t_ ; _w_ ) _≃ p_ ( _xt−_ 1 _| xt_ ). It can be shown, thanks to a **<u>variational bound</u>** <u>,</u> that if this one-step reverse process is accurate enough, sampling _xT ∼ p_ ( _xT_ ) and denoising _T_ steps with _f_ results in _x_ 0 that follows _p_ ( _x_ 0). 

Training _f_ can be achieved by generating a large number of sequences _x_<sup>(</sup> 0<sup>_n_)</sup><sup>_,...,x_(</sup> _T_<sup>_n_), picking a</sup><sup>_tn_</sup> in each, and maximizing 



<!-- Start of picture text -->
�log f � x ( tn n − ) 1 ,x t ( n n ) ,tn ; w � .<br>n<br><!-- End of picture text -->

Given their diffusion process, Ho et al. [2020] have a denoising of the form: 



<!-- Start of picture text -->
xt− 1  | xt ∼ 𝒩 ( xt  + f ( xt,t ; w ); σt ) , (7.1)<br><!-- End of picture text -->

where _σt_ is defined analytically. 

In practice, such a model initially hallucinates structures by pure luck in the random noise, and 

144

---

<!-- Trang 145 -->
then gradually builds more elements that emerge from the noise by reinforcing the most likely continuation of the image obtained thus far. 

This approach can be extended to textconditioned synthesis, to generate images that match a description. For instance, Nichol et al. [2021] add to the mean of the denoising distribution of Equation 7.1 a bias that goes in the direction of increasing the CLIP matching score (see § 6.6) between the produced image and the conditioning text description. 

145

---

<!-- Trang 146 -->
# _Chapter 8 The Compute Schism_ 

The scale of deep architectures is critical to their performance and, as we saw in § 3.7, **<u>Large Lan</u>** - **<u>guage Models</u>** in particular may require amounts of memory and computation that greatly exceed those of consumer hardware. 

While training such a model from scratch requires resources available only to large corporations or public bodies, techniques have been developed to allow inference and adaptation to specific tasks under strong resource constraints. Allowing to run models locally instead of through a provider may be highly desirable for cost or confidentiality reasons. 

146

---

<!-- Trang 147 -->
# _8.1 Prompt Engineering_ 

The simplest strategy to specialize or improve a Large Language Model with a limited computational budget is to use **<u>prompt engineering</u>** <u>, that</u> is, to carefully craft the beginning of the text sequence to bias the autoregressive process [Sahoo et al., 2024]. This approach moves a part of the information traditionally encoded in the model’s parameters to the input. 

We saw in § 7.1 a simple example of few-shot prediction, to use an LLM for a text classification task without fine-tuning. A long and sophisticated prompt allows generalizing this strategy to complex tasks. 

Since the prompt’s role is to leverage the “good” biases that were present in the training set, it benefits from surprising strategies such as stating that the response is generated by a skilled professional [Xu et al., 2023]. 

The **<u>context size</u>** of a language model, that is, the number of tokens it can operate on, directly modulates the quantity of information that can be provided in the prompt. This is mostly constrained by the computational cost of standard attention models, which is quadratic with the context size (see § 4.8). 

147

---

<!-- Trang 148 -->
Q: Gina has 105 beans, she gives 23 beans to Bob, and prepares a soup with 53 beans. How many beans are left? A: There are 29 beans left. 

Q: I prepare 53 pancakes, eat 5 of them and give 7 to Gina. I then prepare 26 more. How many pancakes are left? A: **27 pancakes are left.** 

Q: Gina has 105 beans, she gives 23 beans to Bob, and prepares a soup with 53 beans. How many beans are left? A: Let’s proceed step by step: Gina has 105 beans, she gives 23 beans to Bob (82 left), and prepares a soup with 53 beans (29 left). So there are 29 beans left. 

Q: I prepare 53 pancakes, eat 5 of them and give 7 to Gina. I then prepare 26 more. How many pancakes are left? A: Let’s proceed step by step: **53 pancakes, eat 5 of them (48 left), give 7 to Gina (41 left), prepare 26 more (67 left). So there are 67 pancakes left.** 

Figure 8.1: _Example of a chain-of-thought to improve the response of the Llama-3-8B base model. In the two examples, the beginning of the text in normal font is the prompt, and the generated part is indicated in bold. The generation without chain-of-thought (top) leads to an incorrect answer, while the generation with it (bottom) generates a correct answer, by explicitly producing multiple simple arithmetic operations._ 

148

---

<!-- Trang 149 -->
# _Chain of Thought_ 

A remarkable type of prompting aims at making the model generate intermediate steps before generating the response itself. 

Such a **<u>chain</u>** - **<u>of</u>** - **<u>thought</u>** is composed of successive steps that are simpler, hence have been better modeled during training, and are predicted more deterministically [Wei et al., 2022; Kojima et al., 2022]. See Figure 8.1 for an example. 

# _Retrieval-Augmented Generation_ 

Prompt engineering can also be put to use to connect a language model to an external knowledge base. It plays the role of a smart interface that allows the end user to formulate questions in natural language and get back a response that combines information that is not encoded in the model’s parameters [Lewis et al., 2020]. 

For such **<u>Retrieval</u>** - **<u>Augmented Generation</u>** <u>(</u> **<u>RAG</u>** <u>), an embedding model is used to retrieve</u> documents whose embedding is correlated to that of the user’s query. Then, a prompt is constructed by joining these retrieved documents with instructions to combine them, and the generative model produces the response to the user. 

149

---

<!-- Trang 150 -->
# _8.2 Quantization_ 

Although training or generating multiple streams can benefit from high-end parallel computing devices, deployment of a Large Language Model for individual use requires generally single-stream inference, which is bounded by memory size and speed far more than by computation. 

As stated in § 2.1, parameters, activations, and gradients are usually encoded with 32 or 16 bits. The precision it provides is necessary for training, to allow gradual changes to accumulate. 

However, since activations are the sums of many terms, **<u>quantization</u>** during inference is mitigated by an averaging effect. This is even more true with large architectures, and models quantized down to 6 or 4 bits per parameter exhibit remarkable performance. Additionally to reducing the memory footprint, quantization also improves inference speed significantly. 

This has motivated the development of software to quantize existing models with **<u>Post</u>** - **<u>Training Quantization</u>** <u>, and run them in single-</u> stream inference on consumer hardware, such as llama.cpp [Llama.cpp, 2023]. This framework implements multiple formats, that apply specific 

150

---

<!-- Trang 151 -->
<!-- Start of picture text -->
6 . 5<br>6<br>5 . 5<br>2 4 8 16 32<br>Size (Gigabytes)<br>Perplexity<br><!-- End of picture text -->

Figure 8.2: **_<u>Perplexity</u>_** _of quantized versions of the language models Llama-7B (blue) and 13B (red) [Touvron et al., 2023] on the wikitext corpus, as a function of the parameters’ memory footprint. The crosses are the original FP16 models and the dots correspond to different levels of quantization with llama.cpp [Llama.cpp, 2023]._ 

quantization levels for the different weight matrices of a language model. For instance the quantization may use more bits for the _W_<sup>**V**</sup> weights of the attention blocks, and for the weights of the feed-forward blocks. 

An example of llama.cpp’s quantization is _Q_ 4_1. 

151

---

<!-- Trang 152 -->
It quantizes individually sub-blocks of 32 entries of the original weight matrix by storing for each a scaling factor _d_ and a bias _m_ in the original FP16 encoding, and encoding each entry _x_ with 4 bits as a value _q ∈{_ 0 _,...,_ 2<sup>4</sup> _−_ 1 _}_ . The resulting de-quantized value being _x_ ˜ = _dq_ + _m_ . 

Such a block was encoded originally as 32 values in FP16, hence 64 bytes, while the quantized version needs 4 bytes for _q_ and _m_ and 32 _·_ 4 bits = 16 bytes for the entries, hence a total of 20 bytes. 

Such an aggressive quantization surprisingly degrades only marginally the performance of the models, as illustrated on Figure 8.2. 

An alternative to Post-Training Quantization is **<u>Quantization</u>** - **<u>Aware Training</u>** that applies quantization during the forward pass but keeps highprecision encoding of parameters and gradients, and propagates the gradients during the backward pass as if there was no quantization [Ma et al., 2024]. 

152

---

<!-- Trang 153 -->
# _8.3 Adapters_ 

As we saw in § 3.6, fine-tuning is a key strategy to reuse pre-trained models. Since it aims at making only minor changes to an existing model, techniques have been developed that add components with few parameters, referred to as **<u>adapters</u>** <u>, to the pre-trained architecture, and</u> freeze all the original parameters [Houlsby et al., 2019]. 

The current dominant method is the **<u>Low</u>** - **<u>Rank Adaptation</u>** <u>(</u> **<u>LoRA</u>** <u>),</u> which adds low-rank corrections to some of the model’s weight matrices [Hu et al., 2021]. 

Formally, given a linear operation of the form _XW_<sup>T</sup> , where _X_ is a _N × D_ tensor of activations for a batch of _N_ samples, and _W_ is a _C × D_ weight matrix, the LoRA adapter replaces this operation with _X_ ( _W_ + _BA_ )<sup>T</sup> , where _A_ and _B_ are two trainable matrices of size _R × D_ and _C × R_ respectively, with _R ≪_ min( _C,D_ ), and the matrix _W_ is removed from the trainable parameters. The matrix _A_ is initialized with random Gaussian values, and _B_ is set to zero, so that the fine-tuning starts with a model that computes an output identical to that of the original one. 

153

---

<!-- Trang 154 -->
The total number of parameters to optimize with this approach is generally a few percent of the number of parameters in the original model. 

The standard procedure to fine-tune a **<u>trans</u>** - **<u>former</u>** with such adapters is to change only the weight matrices in the attention blocks, and to keep the **<u>MLP</u>** of the feed-forward blocks unchanged. The same strategy has been used successfully to tune diffusion denoising models by fine-tuning the attention blocks responsible for the text-based conditioning. 

Since fine-tuning with LoRA adapters drastically reduces the number of trainable parameters, it reduces the memory footprint required by optimizers such as **<u>Adam</u>** <u>,</u> which generally store two running average per parameter to optimize. Also, it reduces slightly the computation during the **<u>backward pass</u>** <u>.</u> 

For commercial applications that require a large number of fine-tuned models, the _AB_ pairs can be stored separately from the original model, which has to be stored only once. And finally, contrary to other type of adapters, the modifications can be integrated into the original architecture, simply by adding _AB_ to _W_ , resulting in an architecture and parameter count for inference 

154

---

<!-- Trang 155 -->
strictly identical to that of the base model. 

We saw that quantization degrade models’ accuracy only marginally. However, gradient descent requires high precision in both the gradient and the trained parameters, to allow the accumulation of small changes. The QLoRA approach combines a quantized base model and unquantized **<u>Low</u>** - **<u>Rank Adaptation</u>** to reduce the memory requirement even more [Dettmers et al., 2023]. 

155

---

<!-- Trang 156 -->
# _8.4 Model merging_ 

An alternative to the fine-tuning and prompting methods seen in the previous sections consists of combining multiple models with diverse capabilities into a single one, without additional training. 

**<u>Model merging</u>** relies on the compatibility between multiple fine-tuned versions of a base model. 

Ilharco et al. [2022] showed that models obtained by fine-tuning a **<u>CLIP</u>** base model on several image classification data-sets can be combined in the parameter space, where they exhibit **<u>Task Arithmetic</u>** properties. 

Formally, let _θ_ be the parameter vector of a pretrained model, and for _t_ = 1 _,...,T_ , let _θt_ and _τt_ = _θt − θ_ be respectively the parameters after fine-tuning on task _t_ and the corresponding residual. Experiments show that the model with parameters _θ_ + _τ_ 1 + _···_ + _τT_ exhibits multi-task capabilities. Similarly, subtracting a _τt_ degrades the performance on the corresponding task. 

Methods have been developed to reduce the interference between the different residuals and improve the performance when the number of 

156

---

<!-- Trang 157 -->
tasks increases [Yadav et al., 2023; Yu et al., 2023]. 

An alternative to merging models in parameter space is to recombine their layers. Akiba et al. [2024] combine merging the parameters and re-combining layers, and rely on a stochastic optimization to deal with the combinatorial explosion. Experiments with three fine-tuned versions of Mistral-7B [Jiang et al., 2023] show that combining these two merging strategies outperforms both of them. 

157

---

<!-- Trang 158 -->
# _The Missing Bits_ 

For the sake of concision, this volume skips many important topics, in particular: 

_Recurrent Neural Networks_ 

Before attention models showed greater performance, **<u>Recurrent Neural Networks</u>** <u>(</u> **<u>RNN</u>** <u>) were</u> the standard approach for dealing with temporal sequences such as text or sound samples. These architectures possess an internal **<u>hidden state</u>** that gets updated each time a component of the sequence is processed. Their main components are layers such as LSTM [Hochreiter and Schmidhuber, 1997] or GRU [Cho et al., 2014]. 

Training a recurrent architecture amounts to unfolding it in time, which results in a long composition of operators. This has historically prompted the design of key techniques now used for deep architectures such as **<u>rectif</u>** i **<u>ers</u>** and gating, a form of **<u>skip connections</u>** which are mod- 

158

---

<!-- Trang 159 -->
ulated dynamically. 

One of the key drawbacks of traditional recurrent architectures is that the structure of the computation _xt_ +1 = _f_ ( _xt_ ) imposes to process the input sequence serially, which takes a time proportional to _T_ . In contrast, transformers, for instance, can take advantage of parallel computation, resulting in a constant time if enough computing units are available. 

This is addressed by architectures such as QRNN [Bradbury et al., 2016], S4 [Gu et al., 2021], or Mamba [Gu and Dao, 2023], whose recurrent operations are affine so that the _f_<sup>_t_</sup> themselves, and consequently the _xt_ = _f_<sup>_t_</sup> ( _x_ 0), can be computed in parallel, resulting in a constant time if _f_ does not depend on _t_ and log _T_ otherwise, again if enough parallel computing units are available. 

# _Autoencoder_ 

An **<u>autoencoder</u>** is a model that maps an input signal, possibly of high dimension, to a lowdimension latent representation, and then maps it back to the original signal, ensuring that information has been preserved. We saw it in § 6.1 for denoising, but it can also be used to automatically discover a meaningful low-dimension 

159

---

<!-- Trang 160 -->
parameterization of the data manifold. 

The **<u>Variational Autoencoder</u>** <u>(</u> **<u>VAE</u>** <u>) proposed by</u> Kingma and Welling [2013] is a generative model with a similar structure. It imposes, through the loss, a pre-defined distribution on the latent representation. This allows, after training, the generation of new samples by sampling the latent representation according to this imposed distribution and then mapping back through the decoder. 

_Generative Adversarial Networks_ 

Another approach to density modeling is the **<u>Generative Adversarial Networks</u>** <u>(</u> **<u>GAN</u>** <u>) intro-</u> duced by Goodfellow et al. [2014]. This method combines a **<u>generator</u>** <u>, which takes a random in-</u> put following a fixed distribution as input and produces a structured signal such as an image, and a **<u>discriminator</u>** <u>,</u> which takes a sample as input and predicts whether it comes from the training set or if it was generated by the generator. 

Training optimizes the discriminator to minimize a standard cross-entropy loss, and the generator to maximize the discriminator’s loss. It can be shown that, at equilibrium, the gener- 

160

---

<!-- Trang 161 -->
ator produces samples indistinguishable from real data. In practice, when the gradient flows through the discriminator to the generator, it informs the latter about the cues that the discriminator uses that need to be addressed. 

# _Graph Neural Networks_ 

Many applications require processing signals which are not organized regularly on a grid. For instance, proteins, 3D meshes, geographic locations, or social interactions are more naturally structured as graphs. Standard convolutional networks or even attention models are poorly adapted to process such data, and the tool of choice for such a task is **<u>Graph Neural Networks</u>** <u>(</u> **<u>GNN</u>** <u>) [Scarselli et al., 2009].</u> 

These models are composed of layers that compute activations at each vertex by combining linearly the activations located at its immediate neighboring vertices. This operation is very similar to a standard convolution, except that the data structure does not reflect any geometrical information associated with the feature vectors they carry. 

161

---

<!-- Trang 162 -->
# _Self-supervised training_ 

As stated in § 7.1, even though they are trained only to predict the next word, **<u>Large Language Models</u>** trained on large unlabeled datasets such as **<u>GPT</u>** (see § 5.3) are able to solve various tasks, such as identifying the grammatical role of a word, answering questions, or even translating from one language to another [Radford et al., 2019]. 

Such models constitute one category of a larger class of methods that fall under the name of **<u>self</u>** - **<u>supervised learning</u>** <u>, and try to take advantage</u> of unlabeled datasets [Balestriero et al., 2023]. 

The key principle of these methods is to define a task that does not require labels but necessitates feature representations which are useful for the real task of interest, for which a small labeled dataset exists. In computer vision, for instance, image features can be optimized so that they are **<u>invariant</u>** to data transformations that do not change the semantic content of the image, while being statistically uncorrelated [Zbontar et al., 2021]. 

In both NLP and computer vision, a powerful generic strategy is to train a model to recover parts of the signal that have been masked [Devlin 

162

---

<!-- Trang 163 -->
et al., 2018; Zhou et al., 2021].
163

---

<!-- Trang 164 -->
# _Bibliography_ 

- T. Akiba, M. Shing, Y. Tang, et al. Evolutionary Optimization of Model Merging Recipes. _CoRR_ , abs/2403.13187, 2024. [pdf]. 157 

- J. L. Ba, J. R. Kiros, and G. E. Hinton. Layer Normalization. _CoRR_ , abs/1607.06450, 2016. [pdf]. 83 

- R. Balestriero, M. Ibrahim, V. Sobal, et al. A Cookbook of Self-Supervised Learning. _CoRR_ , abs/2304.12210, 2023. [pdf]. 162 

- A. Baydin, B. Pearlmutter, A. Radul, and J. Siskind. Automatic differentiation in machine learning: a survey. _CoRR_ , abs/1502.05767, 2015. [pdf]. 42 

- M. Belkin, D. Hsu, S. Ma, and S. Mandal. Reconciling modern machine learning and the bias-variance trade-off. _CoRR_ , abs/1812.11118, 2018. [pdf]. 50 

164

---

<!-- Trang 165 -->
- I. Beltagy, M. Peters, and A. Cohan. Longformer: The Long-Document Transformer. _CoRR_ , abs/2004.05150, 2020. [pdf]. 91 

- R. Bommasani, D. Hudson, E. Adeli, et al. On the Opportunities and Risks of Foundation Models. _CoRR_ , abs/2108.07258, 2021. [pdf]. 140 

- J. Bradbury, S. Merity, C. Xiong, and R. Socher. Quasi-Recurrent Neural Networks. _CoRR_ , abs/1611.01576, 2016. [pdf]. 159 

- T. Brown, B. Mann, N. Ryder, et al. Language Models are Few-Shot Learners. _CoRR_ , abs/2005.14165, 2020. [pdf]. 54, 113, 139 

- S. Bubeck, V. Chandrasekaran, R. Eldan, et al. Sparks of Artificial General Intelligence: Early experiments with GPT-4. _CoRR_ , abs/2303.12712, 2023. [pdf]. 140 

- T. Chen, B. Xu, C. Zhang, and C. Guestrin. Training Deep Nets with Sublinear Memory Cost. _CoRR_ , abs/1604.06174, 2016. [pdf]. 43 

- K. Cho, B. van Merrienboer, Ç. Gülçehre, et al. Learning Phrase Representations using RNN Encoder-Decoder for Statistical Machine Translation. _CoRR_ , abs/1406.1078, 2014. [pdf]. 158 

165

---

<!-- Trang 166 -->
- A. Chowdhery, S. Narang, J. Devlin, et al. PaLM: Scaling Language Modeling with Pathways. _CoRR_ , abs/2204.02311, 2022. [pdf]. 9, 54, 140 

- G. Cybenko. Approximation by superpositions of a sigmoidal function. _Mathematics of Control, Signals, and Systems_ , 2(4):303–314, December 1989. [pdf]. 99 

- J. Deng, W. Dong, R. Socher, et al. ImageNet: A Large-Scale Hierarchical Image Database. In _Conference on Computer Vision and Pattern Recognition (CVPR)_ , 2009. [pdf]. 51 

- T. Dettmers, A. Pagnoni, A. Holtzman, and L. Zettlemoyer. QLoRA: Efficient Finetuning of Quantized LLMs. _CoRR_ , abs/2305.14314, 2023. [pdf]. 155 

- J. Devlin, M. Chang, K. Lee, and K. Toutanova. BERT: Pre-training of Deep Bidirectional Transformers for Language Understanding. _CoRR_ , abs/1810.04805, 2018. [pdf]. 54, 115, 162 

- A. Dosovitskiy, L. Beyer, A. Kolesnikov, et al. An Image is Worth 16x16 Words: Transformers for Image Recognition at Scale. _CoRR_ , abs/2010.11929, 2020. [pdf]. 113, 114 

166

---

<!-- Trang 167 -->
- K. Fukushima. Neocognitron: A self-organizing neural network model for a mechanism of pattern recognition unaffected by shift in position. _Biological Cybernetics_ , 36(4):193–202, April 1980. [pdf]. 2 

- Y. Gal and Z. Ghahramani. Dropout as a Bayesian Approximation: Representing Model Uncertainty in Deep Learning. _CoRR_ , abs/1506.02142, 2015. [pdf]. 78 

- X. Glorot and Y. Bengio. Understanding the difficulty of training deep feedforward neural networks. In _International Conference on Artificial Intelligence and Statistics (AISTATS)_ , 2010. [pdf]. 44, 62 

- X. Glorot, A. Bordes, and Y. Bengio. Deep Sparse Rectifier Neural Networks. In _International Conference on Artificial Intelligence and Statistics (AISTATS)_ , 2011. [pdf]. 71 

- A. Gomez, M. Ren, R. Urtasun, and R. Grosse. The Reversible Residual Network: Backpropagation Without Storing Activations. _CoRR_ , abs/1707.04585, 2017. [pdf]. 43 

- I. J. Goodfellow, J. Pouget-Abadie, M. Mirza, et al. Generative Adversarial Networks. _CoRR_ , abs/1406.2661, 2014. [pdf]. 160 

167

---

<!-- Trang 168 -->
- A. Gu and T. Dao. Mamba: Linear-Time Sequence Modeling with Selective State Spaces. _CoRR_ , abs/2312.00752, 2023. [pdf]. 159 

- A. Gu, K. Goel, and C. Ré. Efficiently Modeling Long Sequences with Structured State Spaces. _CoRR_ , abs/2111.00396, 2021. [pdf]. 159 

- K. He, X. Zhang, S. Ren, and J. Sun. Deep Residual Learning for Image Recognition. _CoRR_ , abs/1512.03385, 2015. [pdf]. 52, 84, 85, 103, 105 

- D. Hendrycks and K. Gimpel. Gaussian Error Linear Units (GELUs). _CoRR_ , abs/1606.08415, 2016. [pdf]. 73 

- D. Hendrycks, K. Zhao, S. Basart, et al. Natural Adversarial Examples. _CoRR_ , abs/1907.07174, 2019. [pdf]. 132 

- J. Ho, A. Jain, and P. Abbeel. Denoising Diffusion Probabilistic Models. _CoRR_ , abs/2006.11239, 2020. [pdf]. 142, 143, 144 

- S. Hochreiter and J. Schmidhuber. Long ShortTerm Memory. _Neural Computation_ , 9(8):1735– 1780, 1997. [pdf]. 158 

- N. Houlsby, A. Giurgiu, S. Jastrzebski, et al. Parameter-Efficient Transfer Learning for NLP. _CoRR_ , abs/1902.00751, 2019. [pdf]. 153 

168

---

<!-- Trang 169 -->
- E. Hu, Y. Shen, P. Wallis, et al. LoRA: Low-Rank Adaptation of Large Language Models. _CoRR_ , abs/2106.09685, 2021. [pdf]. 153 

- G. Ilharco, M. Ribeiro, M. Wortsman, et al. Editing Models with Task Arithmetic. _CoRR_ , abs/2212.04089, 2022. [pdf]. 156 

- S. Ioffe and C. Szegedy. Batch Normalization: Accelerating Deep Network Training by Reducing Internal Covariate Shift. In _International Conference on Machine Learning (ICML)_ , 2015. [pdf]. 80 

- A. Jiang, A. Sablayrolles, A. Mensch, et al. Mistral 7B. _CoRR_ , abs/2310.06825, 2023. [pdf]. 157 

- J. Kaplan, S. McCandlish, T. Henighan, et al. Scaling Laws for Neural Language Models. _CoRR_ , abs/2001.08361, 2020. [pdf]. 52, 53 

- A. Katharopoulos, A. Vyas, N. Pappas, and F. Fleuret. Transformers are RNNs: Fast Autoregressive Transformers with Linear Attention. In _Proceedings of the International Conference on Machine Learning (ICML)_ , pages 5294– 5303, 2020. [pdf]. 91 

- D. Kingma and J. Ba. Adam: A Method for Stochastic Optimization. _CoRR_ , abs/1412.6980, 2014. [pdf]. 39 

169

---

<!-- Trang 170 -->
- D. P. Kingma and M. Welling. Auto-Encoding Variational Bayes. _CoRR_ , abs/1312.6114, 2013. [pdf]. 160 

- T. Kojima, S. Gu, M. Reid, et al. Large Language Models are Zero-Shot Reasoners. _CoRR_ , abs/2205.11916, 2022. [pdf]. 149 

- A. Krizhevsky, I. Sutskever, and G. Hinton. ImageNet Classification with Deep Convolutional Neural Networks. In _Neural Information Processing Systems (NIPS)_ , 2012. [pdf]. 8, 101 

- Y. LeCun, B. Boser, J. S. Denker, et al. Backpropagation applied to handwritten zip code recognition. _Neural Computation_ , 1(4):541– 551, 1989. [pdf]. 8 

- Y. LeCun, L. Bottou, Y. Bengio, and P. Haffner. Gradient-based learning applied to document recognition. _Proceedings of the IEEE_ , 86(11): 2278–2324, 1998. [pdf]. 101, 102 

- P. Lewis, E. Perez, A. Piktus, et al. RetrievalAugmented Generation for KnowledgeIntensive NLP Tasks. _CoRR_ , abs/2005.11401, 2020. [pdf]. 149 

- W. Liu, D. Anguelov, D. Erhan, et al. SSD: Single Shot MultiBox Detector. _CoRR_ , abs/1512.02325, 2015. [pdf]. 121, 123 

170

---

<!-- Trang 171 -->
Llama.cpp. Llama.cpp git repository, June 2023. [web]. 150, 151 

- J. Long, E. Shelhamer, and T. Darrell. Fully Convolutional Networks for Semantic Segmentation. _CoRR_ , abs/1411.4038, 2014. [pdf]. 84, 85, 127 

- S. Ma, H. Wang, L. Ma, et al. The Era of 1-bit LLMs: All Large Language Models are in 1.58 Bits. _CoRR_ , abs/2402.17764, 2024. [pdf]. 152 

- A. L. Maas, A. Y. Hannun, and A. Y. Ng. Rectifier nonlinearities improve neural network acoustic models. In _proceedings of the ICML Workshop on Deep Learning for Audio, Speech and Language Processing_ , 2013. [pdf]. 72 

- V. Mnih, K. Kavukcuoglu, D. Silver, et al. Humanlevel control through deep reinforcement learning. _Nature_ , 518(7540):529–533, February 2015. [pdf]. 135, 136 

- A. Nichol, P. Dhariwal, A. Ramesh, et al. GLIDE: Towards Photorealistic Image Generation and Editing with Text-Guided Diffusion Models. _CoRR_ , abs/2112.10741, 2021. [pdf]. 145 

- L. Ouyang, J. Wu, X. Jiang, et al. Training language models to follow instructions with hu- 

171

---

<!-- Trang 172 -->
man feedback. _CoRR_ , abs/2203.02155, 2022. [pdf]. 141 

- R. Pascanu, T. Mikolov, and Y. Bengio. On the difficulty of training recurrent neural networks. In _International Conference on Machine Learning (ICML)_ , 2013. [pdf]. 44 

- A. Radford, J. Kim, C. Hallacy, et al. Learning Transferable Visual Models From Natural Language Supervision. _CoRR_ , abs/2103.00020, 2021. [pdf]. 131, 133 

- A. Radford, J. Kim, T. Xu, et al. Robust Speech Recognition via Large-Scale Weak Supervision. _CoRR_ , abs/2212.04356, 2022. [pdf]. 129 

- A. Radford, K. Narasimhan, T. Salimans, and I. Sutskever. Improving Language Understanding by Generative Pre-Training, 2018. [pdf]. 109, 112, 139 

- A. Radford, J. Wu, R. Child, et al. Language Models are Unsupervised Multitask Learners, 2019. [pdf]. 112, 162 

- O. Ronneberger, P. Fischer, and T. Brox. U-Net: Convolutional Networks for Biomedical Image Segmentation. In _Medical Image Computing and Computer-Assisted Intervention_ , 2015. [pdf]. 84, 85, 127 

172

---

<!-- Trang 173 -->
- P. Sahoo, A. Singh, S. Saha, et al. A Systematic Survey of Prompt Engineering in Large Language Models: Techniques and Applications. _CoRR_ , abs/2402.07927, 2024. [pdf]. 147 

- F. Scarselli, M. Gori, A. C. Tsoi, et al. The Graph Neural Network Model. _IEEE Transactions on Neural Networks (TNN)_ , 20(1):61–80, 2009. [pdf]. 161 

- R. Sennrich, B. Haddow, and A. Birch. Neural Machine Translation of Rare Words with Subword Units. _CoRR_ , abs/1508.07909, 2015. [pdf]. 34 

- J. Sevilla, L. Heim, A. Ho, et al. Compute Trends Across Three Eras of Machine Learning. _CoRR_ , abs/2202.05924, 2022. [pdf]. 8, 52, 54 

- J. Sevilla, P. Villalobos, J. F. Cerón, et al. Parameter, Compute and Data Trends in Machine Learning, May 2023. [web]. 55 

- K. Simonyan and A. Zisserman. Very Deep Convolutional Networks for Large-Scale Image Recognition. _CoRR_ , abs/1409.1556, 2014. [pdf]. 101 

- N. Srivastava, G. Hinton, A. Krizhevsky, et al. Dropout: A Simple Way to Prevent Neural 

173

---

<!-- Trang 174 -->
Networks from Overfitting. _Journal of Machine Learning Research (JMLR)_ , 15:1929–1958, 2014. [pdf]. 77 

- M. Telgarsky. Benefits of depth in neural networks. _CoRR_ , abs/1602.04485, 2016. [pdf]. 47 

- H. Touvron, T. Lavril, G. Izacard, et al. LLaMA: Open and Efficient Foundation Language Models. _CoRR_ , abs/2302.13971, 2023. [pdf]. 151 

- A. Vaswani, N. Shazeer, N. Parmar, et al. Attention Is All You Need. _CoRR_ , abs/1706.03762, 2017. [pdf]. 84, 87, 97, 108, 109, 110 

- J. Wei, X. Wang, D. Schuurmans, et al. Chain of Thought Prompting Elicits Reasoning in Large Language Models. _CoRR_ , abs/2201.11903, 2022. [pdf]. 149 

- B. Xu, A. Yang, J. Lin, et al. ExpertPrompting: Instructing Large Language Models to be Distinguished Experts. _CoRR_ , abs/2305.14688, 2023. [pdf]. 147 

- P. Yadav, D. Tam, L. Choshen, et al. TIESMerging: Resolving Interference When Merging Models. _CoRR_ , abs/2306.01708, 2023. [pdf]. 157 

- L. Yu, B. Yu, H. Yu, et al. Language Models are Super Mario: Absorbing Abilities from 

174

---

<!-- Trang 175 -->
Homologous Models as a Free Lunch. _CoRR_ , abs/2311.03099, 2023. [pdf]. 157 

- J. Zbontar, L. Jing, I. Misra, et al. Barlow Twins: Self-Supervised Learning via Redundancy Reduction. _CoRR_ , abs/2103.03230, 2021. [pdf]. 162 

- M. D. Zeiler and R. Fergus. Visualizing and Understanding Convolutional Networks. In _European Conference on Computer Vision (ECCV)_ , 2014. [pdf]. 69 

- H. Zhao, J. Shi, X. Qi, et al. Pyramid Scene Parsing Network. _CoRR_ , abs/1612.01105, 2016. [pdf]. 127, 128 

- J. Zhou, C. Wei, H. Wang, et al. iBOT: Image BERT Pre-Training with Online Tokenizer. _CoRR_ , abs/2111.07832, 2021. [pdf]. 163 

175

---

<!-- Trang 176 -->
# _Index_ 

1D convolution, 66 2D convolution, 66 

activation, 23, 41 function, 71, 99 map, 69 Adam, 39, 154 adapter, 153 affine operation, 61 artificial neural network, 8, 11 attention operator, 88 autoencoder, 159 

denoising, 118 Autograd, 42 autoregressive model, _see_ model, autoregressive average pooling, 76 

backpropagation, 42 backward pass, 42, 154 basis function regression, 14 batch, 21, 38 

batch normalization, 80, 104 

176

---

<!-- Trang 177 -->
Bellman equation, 135 bias vector, 61, 67 BPE, _see_ Byte Pair Encoding Byte Pair Encoding, 34, 129 cache memory, 21 capacity, 16 causal, 32, 90, 111 model, _see_ model, causal chain rule (derivative), 40 chain rule (probability), 30 chain-of-thought, 140, 149 channel, 23 checkpointing, 43 classification, 18, 26, 101, 120 CLIP, _see_ Contrastive Language-Image Pre-training CLS token, 115 computational cost, 43, 91 context size, 147 Contrastive Language-Image Pre-training, 131, 156 contrastive loss, 27, 131 convnet, _see_ convolutional network convolution, 66 convolutional layer, _see_ layer, convolutional convolutional network, 101 cross-attention block, 94, 109, 111 cross-entropy, 27, 31, 45 

177

---

<!-- Trang 178 -->
data augmentation, 120 deep learning, 8, 11 Deep Q-Network, 135 denoising autoencoder, _see_ autoencoder, denoising density modeling, 18 depth, 41 diffusion model, 142 dilation, 67, 74 discriminator, 160 downscaling residual block, 106 downstream task, 50 DQN, _see_ Deep Q-Network dropout, 77, 91 

embedding layer, _see_ layer, embedding epoch, 48 equivariance, 67, 94 

feed-forward block, 108, 109 few-shot prediction, 139 filter, 66 fine-tune, 124 fine-tuning, 51, 141 flops, 22 forward pass, 41 foundation model, 140 FP32, 22 framework, 23 

178

---

<!-- Trang 179 -->
GAN, _see_ Generative Adversarial Networks GELU, 73 Generative Adversarial Networks, 160 Generative Pre-trained Transformer, 112, 131, 139, 162 generator, 160 GNN, _see_ Graph Neural Network GPT, _see_ Generative Pre-trained Transformer GPU, _see_ Graphical Processing Unit gradient descent, 35, 37, 40, 45 gradient norm clipping, 44 gradient step, 35 Graph Neural Network, 161 Graphical Processing Unit, 8, 20 ground truth, 18 hidden layer, _see_ layer, hidden hidden state, 158 hyper parameter, _see_ parameter, hyper hyperbolic tangent, 72 

image processing, 101 image synthesis, 87, 142 inductive bias, 17, 49, 66, 67, 96 invariance, 76, 94, 96, 162 kernel size, 66, 74 key, 88 

Large Language Model, 51, 56, 88, 139, 146, 162 

179

---

<!-- Trang 180 -->
layer, 41, 59 attention, 87 convolutional, 66, 74, 87, 96, 101, 104, 121, 126, 129 embedding, 95, 111 fully connected, 61, 87, 96, 99, 101 hidden, 99 linear, 61 Multi-Head Attention, 93, 96, 111 normalizing, 80 reversible, 43 layer normalization, 83, 108, 111 Leaky ReLU, 72 learning rate, 35, 50 learning rate schedule, 50 LeNet, 101, 102 linear layer, _see_ layer, linear LLM, _see_ Large Language Model local minimum, 35 logit, 26, 31 LoRA, _see_ Low-Rank Adaptation loss, 12 Low-Rank Adaptation, 153, 155 machine learning, 11, 17, 18 Markovian Decision Process, 134 Markovian property, 134 max pooling, 74, 101 MDP, _see_ Markovian, Decision Process 

180

---

<!-- Trang 181 -->
mean squared error, 14, 26 memory requirement, 43 memory speed, 21 metric learning, 27 MLP, _see_ multi-layer perceptron, 154 model, 12 autoregressive, 30, 31, 139 causal, 33, 91, 111, 112 parametric, 12 pre-trained, 51, 124, 128 model merging, 156 multi-layer perceptron, 45, 99–101, 108 Natural Language Processing, 87 NLP, _see_ Natural Language Processing non-linearity, 71 normalizing layer, _see_ layer, normalizing object detection, 121 overfitting, 17, 48 padding, 67, 74 parameter, 12 hyper, 13, 35, 48, 66, 67, 74, 93, 95 parametric model, _see_ model, parametric peak performance, 22 Perplexity, 151 perplexity, 31 policy, 134 

optimal, 134 

181

---

<!-- Trang 182 -->
pooling, 74 positional encoding, 96, 111 Post-Training Quantization, 150 posterior probability, 26 pre-trained model, _see_ model, pre-trained prompt, 139, 140 engineering, 147 

quantization, 150 Quantization-Aware Training, 152 query, 88 

RAG, _see_ Retrieval-Augmented Generation random initialization, 62 receptive field, 68, 69, 124 rectified linear unit, 71, 158 recurrent neural network, 158 regression, 18 Reinforcement Learning, 134, 141 Reinforcement Learning from Human Feedback, 141 ReLU, _see_ rectified linear unit residual block, 104 connection, 84, 103 network, 47, 84, 103 

ResNet-50, 103 Retrieval-Augmented Generation, 149 return, 134 

182

---

<!-- Trang 183 -->
reversible layer, _see_ layer, reversible RL, _see_ Reinforcement Learning RLHF, _see_ Reinforcement Learning from Human Feeback 

RNN, _see_ recurrent neural network 

scaling laws, 52 self-attention block, 94, 109, 111 self-supervised learning, 162 semantic segmentation, 86, 126 SGD, _see_ stochastic gradient descent Single Shot Detector, 121 skip connection, 84, 127, 158 softargmax, 26, 89 softmax, 26 speech recognition, 129 SSD, _see_ Single Shot Detector stochastic gradient descent, 38, 45, 52 stride, 67, 74 supervised learning, 19 

Tanh, _see_ hyperbolic tangent Task Arithmetic, 156 tensor, 23 tensor cores, 21 Tensor Processing Unit, 21 test set, 48 text synthesis, 139 token, 30 

183

---

<!-- Trang 184 -->
tokenizer, 34, 129 TPU, _see_ Tensor Processing Unit trainable parameter, 12, 23, 52 training, 12 training set, 12, 25, 48 Transformer, 47, 84, 88, 96, 108, 110, 129 transformer, 154 transposed convolution, 69, 126 underfitting, 16 universal approximation theorem, 99 unsupervised learning, 19 

VAE, _see_ variational, autoencoder validation set, 48 value, 88 vanishing gradient, 44, 58 variational autoencoder, 160 bound, 144 Vision Transformer, 113, 131 ViT, _see_ Vision Transformer vocabulary, 30 

weight, 13 decay, 28 matrix, 61 

zero-shot prediction, 132 

184

---

<!-- Trang 185 -->
This book is licensed under the Creative Commons BY-NC-SA 4.0 International License. 



<!-- Start of picture text -->
V1.2–May 19, 2024<br><!-- End of picture text -->

185
