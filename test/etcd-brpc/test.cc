POST / user / _doc
{
    "settings" : {
        "analysis" : {
            "analyzer" : {
                "ik" : {
                    "tokenizer" : "ik_max_word"
                }
            }
        }
    },
    "mappings":
    {
        "dynamic" : true,
        "properties":
        {
            "nickname" : {
                "type" : "text",
                "analyzer" : "ik_max_word"
            },
            "user_id" : {
                "type" : "keyword",
                "analyzer" : "standard"
            },
            "phone" : {
                    "type" : "keyword",
                    "analyzer" : "standard"
            },
            "description" : {
                    "type" : "text",
                    "enabled" : false
            },
            "avatar_id":
            {
                "type" : "keyword"
                         "enabled" : false
            }
        }
    }
}