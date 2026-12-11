#pragma once

#include <array>
#include <cstddef>
#include <string_view>

enum class PracticeLanguage { Chinese, English };
enum class RoundMode { Beginner, Paragraph, Mistakes };

struct PinyinSpan {
    std::size_t offset = 0;
    std::u32string_view target;
    std::string_view syllables;
};

struct Question {
    std::string_view id;
    PracticeLanguage language;
    std::u32string_view text;
    std::array<PinyinSpan, 6> pinyin{};
};

inline constexpr Question kChineseShorts[]{
    {"zh01", PracticeLanguage::Chinese, U"你好，小猫今天过得好吗？",
     {{{0, U"你好", "ni hao"}, {3, U"小猫", "xiao mao"}, {5, U"今天", "jin tian"}, {7, U"过得", "guo de"}, {9, U"好吗", "hao ma"}}}},
    {"zh02", PracticeLanguage::Chinese, U"小船慢慢靠岸停在树旁。",
     {{{0, U"小船", "xiao chuan"}, {2, U"慢慢", "man man"}, {4, U"靠岸", "kao an"}, {6, U"停在", "ting zai"}, {8, U"树旁", "shu pang"}}}},
    {"zh03", PracticeLanguage::Chinese, U"晚风很轻，吹过门前柳树。",
     {{{0, U"晚风", "wan feng"}, {2, U"很轻", "hen qing"}, {5, U"吹过", "chui guo"}, {7, U"门前", "men qian"}, {9, U"柳树", "liu shu"}}}},
    {"zh04", PracticeLanguage::Chinese, U"这只小猫真的会唱歌吗？",
     {{{0, U"这只", "zhe zhi"}, {2, U"小猫", "xiao mao"}, {4, U"真的", "zhen de"}, {6, U"会", "hui"}, {7, U"唱歌", "chang ge"}, {9, U"吗", "ma"}}}},
    {"zh05", PracticeLanguage::Chinese, U"你好，小鸭也来池边玩了。",
     {{{0, U"你好", "ni hao"}, {3, U"小鸭", "xiao ya"}, {5, U"也来", "ye lai"}, {7, U"池边", "chi bian"}, {9, U"玩了", "wan le"}}}},
    {"zh06", PracticeLanguage::Chinese, U"小猫趴在窗台听雨点声。",
     {{{0, U"小猫", "xiao mao"}, {2, U"趴在", "pa zai"}, {4, U"窗台", "chuang tai"}, {6, U"听", "ting"}, {7, U"雨点声", "yu dian sheng"}}}},
    {"zh07", PracticeLanguage::Chinese, U"月亮照着河边那只小船。",
     {{{0, U"月亮", "yue liang"}, {2, U"照着", "zhao zhe"}, {4, U"河边", "he bian"}, {6, U"那只", "na zhi"}, {8, U"小船", "xiao chuan"}}}},
    {"zh08", PracticeLanguage::Chinese, U"小狗绕着树追自己影子。",
     {{{0, U"小狗", "xiao gou"}, {2, U"绕着", "rao zhe"}, {4, U"树", "shu"}, {5, U"追", "zhui"}, {6, U"自己", "zi ji"}, {8, U"影子", "ying zi"}}}},
    {"zh09", PracticeLanguage::Chinese, U"清晨鸟儿醒来飞过屋顶。",
     {{{0, U"清晨", "qing chen"}, {2, U"鸟儿", "niao er"}, {4, U"醒来", "xing lai"}, {6, U"飞过", "fei guo"}, {8, U"屋顶", "wu ding"}}}},
    {"zh10", PracticeLanguage::Chinese, U"叶子上沾着一颗小水珠。",
     {{{0, U"叶子", "ye zi"}, {2, U"上", "shang"}, {3, U"沾着", "zhan zhe"}, {5, U"一颗", "yi ke"}, {7, U"小水珠", "xiao shui zhu"}}}},
    {"zh11", PracticeLanguage::Chinese, U"松鼠在树下找到小松果。",
     {{{0, U"松鼠", "song shu"}, {2, U"在", "zai"}, {3, U"树下", "shu xia"}, {5, U"找到", "zhao dao"}, {7, U"小松果", "xiao song guo"}}}},
    {"zh12", PracticeLanguage::Chinese, U"大片云朵在山顶散开了。",
     {{{0, U"大片", "da pian"}, {2, U"云朵", "yun duo"}, {4, U"在", "zai"}, {5, U"山顶", "shan ding"}, {7, U"散开了", "san kai le"}}}},
    {"zh13", PracticeLanguage::Chinese, U"窗边放着一盆白色小花。",
     {{{0, U"窗边", "chuang bian"}, {2, U"放着", "fang zhe"}, {4, U"一盆", "yi pen"}, {6, U"白色", "bai se"}, {8, U"小花", "xiao hua"}}}},
    {"zh14", PracticeLanguage::Chinese, U"几条小鱼游过石桥下面。",
     {{{0, U"几条", "ji tiao"}, {2, U"小鱼", "xiao yu"}, {4, U"游过", "you guo"}, {6, U"石桥", "shi qiao"}, {8, U"下面", "xia mian"}}}},
    {"zh15", PracticeLanguage::Chinese, U"我们明天一起去海边玩。",
     {{{0, U"我们", "wo men"}, {2, U"明天", "ming tian"}, {4, U"一起", "yi qi"}, {6, U"去", "qu"}, {7, U"海边", "hai bian"}, {9, U"玩", "wan"}}}},
    {"zh16", PracticeLanguage::Chinese, U"奶奶煮好米饭等我回家。",
     {{{0, U"奶奶", "nai nai"}, {2, U"煮好", "zhu hao"}, {4, U"米饭", "mi fan"}, {6, U"等我", "deng wo"}, {8, U"回家", "hui jia"}}}},
    {"zh17", PracticeLanguage::Chinese, U"红风筝飞过田野和小河。",
     {{{0, U"红风筝", "hong feng zheng"}, {3, U"飞过", "fei guo"}, {5, U"田野", "tian ye"}, {7, U"和", "he"}, {8, U"小河", "xiao he"}}}},
    {"zh18", PracticeLanguage::Chinese, U"街边路灯很快亮了起来。",
     {{{0, U"街边", "jie bian"}, {2, U"路灯", "lu deng"}, {4, U"很快", "hen kuai"}, {6, U"亮了", "liang le"}, {8, U"起来", "qi lai"}}}},
    {"zh19", PracticeLanguage::Chinese, U"阵阵花香飘进空教室里。",
     {{{0, U"阵阵", "zhen zhen"}, {2, U"花香", "hua xiang"}, {4, U"飘进", "piao jin"}, {6, U"空", "kong"}, {7, U"教室里", "jiao shi li"}}}},
    {"zh20", PracticeLanguage::Chinese, U"雨停了，我们出门去走走！",
     {{{0, U"雨", "yu"}, {1, U"停了", "ting le"}, {4, U"我们", "wo men"}, {6, U"出门", "chu men"}, {8, U"去", "qu"}, {9, U"走走", "zou zou"}}}},
};

inline constexpr Question kEnglishShorts[]{
    {"en01", PracticeLanguage::English, U"Can cats nap?"},
    {"en02", PracticeLanguage::English, U"Is the tea warm?"},
    {"en03", PracticeLanguage::English, U"Can a duck hum?"},
    {"en04", PracticeLanguage::English, U"A brown dog ran."},
    {"en05", PracticeLanguage::English, U"Two owls fly."},
    {"en06", PracticeLanguage::English, U"Rain dots the glass."},
    {"en07", PracticeLanguage::English, U"A red kite climbs."},
    {"en08", PracticeLanguage::English, U"Where is my hat?"},
    {"en09", PracticeLanguage::English, U"Three ants share a crumb."},
    {"en10", PracticeLanguage::English, U"Look at the moon!"},
    {"en11", PracticeLanguage::English, U"Moss lines the stone."},
    {"en12", PracticeLanguage::English, U"She drew a tiny fox."},
    {"en13", PracticeLanguage::English, U"The bell rang twice."},
    {"en14", PracticeLanguage::English, U"Clouds hide the sun."},
    {"en15", PracticeLanguage::English, U"Can you count to ten?"},
    {"en16", PracticeLanguage::English, U"Birds rest on the fence."},
    {"en17", PracticeLanguage::English, U"Toast smells good."},
    {"en18", PracticeLanguage::English, U"The blue jar is full."},
    {"en19", PracticeLanguage::English, U"Jo saw a snail."},
    {"en20", PracticeLanguage::English, U"Turn left at the oak."},
};

inline constexpr Question kChineseParagraphs[]{
    {"zhp01", PracticeLanguage::Chinese,
     U"雨停了，小猫来到窗边，看见一只小鸟落在刚被雨水洗过的桂花树上，脚下的细枝被压得轻轻晃动。"
     U"小鸟抖掉翅膀上的水珠，又跳到稍高的枝头，歪着脑袋朝小猫这边看了一眼，还啄了啄紧挨着叶柄的一粒小果子，果子随即滚落到草丛里。"
     U"小猫没有叫，只是把下巴搁在窗台上，安静地看着它，直到屋檐上最后一滴水落进花盆。"
     U"过了一会儿，小鸟飞走了，小猫还坐在窗边，看夕阳把湿漉漉的石板照得发亮，连墙角的青苔也泛着光。"
     U"直到屋里响起倒猫粮的声音，它才跳下窗台，绕过门口那双还没干的雨鞋，循着香味跑进厨房，尾巴扫过门帘，带得门帘上的小铃铛也轻轻响了两声。"},
    {"zhp02", PracticeLanguage::Chinese,
     U"傍晚，爷爷把小船系在柳树旁，回头招呼我一起坐下，还用袖口擦掉石阶上白天留下的雨水。"
     U"河水轻轻碰着船头，几条小鱼从石阶边游过，一转身便钻进了水下长长的草叶里，只剩漂在水面上的一片落叶慢慢转了半圈，顺着河水往下游漂去。"
     U"我们坐在河边，看天色慢慢变暗，听远处有人隔着河喊孩子回去吃饭，声音沿着水面传得很远。"
     U"爷爷指给我看对岸亮起的第一盏灯，说他小时候也爱坐在这里等船，有时还会带一根钓竿，用剩下的米饭捏几团鱼饵，等到天黑再提着空桶回家。"
     U"村里的灯都亮起来时，爷爷牵着我的手沿原路回家，我还回头看了一眼柳树下那只轻轻摇晃的小船。"},
    {"zhp03", PracticeLanguage::Chinese,
     U"清晨，我推开院门，在门口发现一串小脚印，每个脚印旁边都有几滴水，像是刚刚踩出来的。"
     U"脚印穿过湿泥，绕开院子中央的大水坑，一直通向墙角那只种着薄荷的蓝色花盆，旁边几片叶子被碰歪了，空气里闻得到一点清新的薄荷香。"
     U"我绕过去一看，一只小狗正蹲在花盆后面摇尾巴，鼻子上还沾着一点湿泥，脚边躺着一只旧球。"
     U"它见我走近，便把球叼起来，轻轻放在我的鞋子旁，然后往后退了两步，眼睛一直盯着我的手。"
     U"我把球扔到草地上，它飞快地跑过去，又踩出一串歪歪扭扭的小脚印，这次还把水溅到了自己背上，叼着球跑回来时，又甩着耳朵把水抖到了我的裤脚上。"},
    {"zhp04", PracticeLanguage::Chinese,
     U"厨房里传来米饭的香味，我洗好手，把碗筷一副副摆上桌，还把爷爷常用的蓝边碗放在靠窗的位置。"
     U"弟弟双手捧着一盘青菜走过来，妈妈端来刚煮好的汤，提醒我们先把桌中央的水壶往旁边挪一挪，给碗底垫上一块木板，免得把桌面烫出印子。"
     U"全家围坐在一起，边吃边讲白天遇到的事，弟弟说放学路上的小狗一直跟着他，直到巷口才跑回去。"
     U"妈妈笑着给他添了一勺汤，问他明天还想不想走那条小路，他点点头，又低头喝了一小口。"
     U"饭后，我们把桌子擦干净，准备一起去散步，顺便看看楼下那棵刚开花的树，数数树上有多少个花苞，等过几天再下来看看，其中有几朵已经完全张开。"},
    {"zhp05", PracticeLanguage::Chinese,
     U"我们带着风筝走进田野，找了一块平坦的草地，那里离大树很远，跑起来也不会碰到路边的石头。"
     U"起初风很小，风筝只在地上打转，弟弟捡起它，把缠在尾巴上的草叶一片一片摘掉，又举过头顶，迎着风站了一会儿，看着纸尾终于慢慢飘起来。"
     U"等一阵风吹来，我一边跑一边慢慢放线，弟弟跑在旁边，提醒我避开地上的小水坑，还催我再快一点。"
     U"风筝终于飞过树梢，弟弟拍着手笑了起来，后来他也接过线轴试了一会儿，直到天快黑了才把线收回来。"
     U"回家的路上，他一直小心抱着风筝，生怕碰坏它的尾巴，快到家时还说明天想再来这片草地，给风筝换一条更亮的红纸尾巴，好让外婆远远就能认出来。"},
};

inline constexpr Question kEnglishParagraphs[]{
    {"enp01", PracticeLanguage::English,
     U"Rain fell softly while the cat slept on a rug beside the back door, with one paw tucked under its chin and its tail curled around the edge of the rug. When the sun came out, a thin patch of light moved across the floor and reached the bottom of the stairs. "
     U"The cat followed it to the window and watched a sparrow shake water from its wings on the fence. Soon the bird flew away, leaving a row of tiny drops along the wood that caught the sunlight whenever the fence shook in the wind. "
     U"The cat stayed in the warm light, turned once on the sill, and fell asleep again, even when a breeze lifted the curtain and brushed it against the cat's whiskers."},
    {"enp02", PracticeLanguage::English,
     U"Mia found a loose button on her coat just before she left for school, while her brother waited by the front door with his backpack hanging from one shoulder. She chose a red thread from a small tin and sewed the button back in place, taking care to match the old holes. "
     U"Her brother held the coat flat while she tied the final knot and pulled it firm. The thread was brighter than the rest, so she could always spot the repaired button, even when she left the coat among all the others by the classroom door. "
     U"On the walk to school, she held the new stitches up to the morning light, and her brother asked whether she could mend his jacket the same way when they got home."},
    {"enp03", PracticeLanguage::English,
     U"The bus stopped beside the river just as the morning fog began to lift, revealing the tiled roofs on the far bank and the chimney of a house that stood close to the water. We crossed the old stone bridge and followed the smell of bread down a narrow lane where the shop signs were still dark. "
     U"A baker had just opened his door and was carrying a tray to the window, where he had placed a cardboard sign to let people know the bread was fresh. We bought two warm rolls and ate them on a bench by the water, brushing crumbs from our coats. "
     U"By the time we left, the fog had cleared from the bridge and we saw our bus turning at the end of the road, so we hurried."},
    {"enp04", PracticeLanguage::English,
     U"An owl called from the tall pine while I was reading on the porch, just as the last light faded behind the shed and the shadows of the fence posts disappeared from the grass. I put down my book and turned off the lamp so I could see the branches against the sky. "
     U"For a moment, the only sound was the wind in the leaves, and I thought the owl had already gone. Then it crossed the yard and landed on a post beyond the fence, turning its head to watch the tall grass move in the dark. "
     U"I stayed on the porch until it lifted its wings and flew over the field, then went inside and left my book by the window so I would remember where to look for the owl the following evening."},
    {"enp05", PracticeLanguage::English,
     U"Ben set a bowl of water near the gate on a hot afternoon, choosing a spot that the sun had not reached and checking that the bowl sat level on the stones. A dusty dog drank from it, sat down in the shade, and looked up at him with its ears lowered. "
     U"Ben brought out a biscuit, set it on the path, and waited quietly by the step so the dog could come closer whenever it felt ready. After a while, the dog ate the biscuit and stretched out beside the bowl with a long sigh. "
     U"Ben went back inside to get his book and read beside the sleeping dog until someone called from the pavement, and the dog wagged its tail before it even opened its eyes."},
};

struct QuestionBank {
    const Question* begin;
    std::size_t size;
};

template<std::size_t N>
constexpr QuestionBank MakeQuestionBank(const Question (&questions)[N]) { return {questions, N}; }

inline QuestionBank BankFor(PracticeLanguage language, RoundMode mode) {
    if (mode == RoundMode::Paragraph) {
        return language == PracticeLanguage::Chinese ? MakeQuestionBank(kChineseParagraphs) : MakeQuestionBank(kEnglishParagraphs);
    }
    return language == PracticeLanguage::Chinese ? MakeQuestionBank(kChineseShorts) : MakeQuestionBank(kEnglishShorts);
}
