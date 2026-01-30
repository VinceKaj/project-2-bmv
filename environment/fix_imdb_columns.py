#!/usr/bin/env python3
"""
Rename columns in IMDB Parquet files to match the schema definitions in imdbTableSchema.cpp
Also convert data types to match the expected types (INTEGER vs VARCHAR)
"""

import pyarrow.parquet as pq
import pyarrow as pa
import os

# Define the expected column names and types for each table based on imdbTableSchema.cpp
# INTEGER() and VARCHAR() from Velox
table_schemas = {
    'aka_name': [
        ('id', pa.int32()), ('person_id', pa.int32()), ('name', pa.string()),
        ('imdb_index', pa.string()), ('name_pcode_cf', pa.string()),
        ('name_pcode_nf', pa.string()), ('surname_pcode', pa.string()), ('md5sum', pa.string())
    ],
    'aka_title': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('title', pa.string()),
        ('imdb_index', pa.string()), ('kind_id', pa.int32()), ('production_year', pa.int32()),
        ('phonetic_code', pa.string()), ('episode_of_id', pa.int32()), ('season_nr', pa.int32()),
        ('episode_nr', pa.int32()), ('note', pa.string()), ('md5sum', pa.string())
    ],
    'cast_info': [
        ('id', pa.int32()), ('person_id', pa.int32()), ('movie_id', pa.int32()),
        ('person_role_id', pa.int32()), ('note', pa.string()), ('nr_order', pa.int32()),
        ('role_id', pa.int32())
    ],
    'char_name': [
        ('id', pa.int32()), ('name', pa.string()), ('imdb_index', pa.string()),
        ('imdb_id', pa.int32()), ('name_pcode_cf', pa.string()),
        ('name_pcode_nf', pa.string()), ('surname_pcode', pa.string())
    ],
    'comp_cast_type': [
        ('id', pa.int32()), ('kind', pa.string())
    ],
    'company_name': [
        ('id', pa.int32()), ('name', pa.string()), ('country_code', pa.string()),
        ('imdb_id', pa.int32()), ('name_pcode_nf', pa.string()),
        ('name_pcode_sf', pa.string()), ('md5sum', pa.string())
    ],
    'company_type': [
        ('id', pa.int32()), ('kind', pa.string())
    ],
    'complete_cast': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('subject_id', pa.int32()),
        ('status_id', pa.int32())
    ],
    'info_type': [
        ('id', pa.int32()), ('info', pa.string())
    ],
    'keyword': [
        ('id', pa.int32()), ('keyword', pa.string()), ('phonetic_code', pa.string())
    ],
    'kind_type': [
        ('id', pa.int32()), ('kind', pa.string())
    ],
    'link_type': [
        ('id', pa.int32()), ('link', pa.string())
    ],
    'movie_companies': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('company_id', pa.int32()),
        ('company_type_id', pa.int32()), ('note', pa.string())
    ],
    'movie_info': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('info_type_id', pa.int32()),
        ('info', pa.string()), ('note', pa.string())
    ],
    'movie_info_idx': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('info_type_id', pa.int32()),
        ('info', pa.string()), ('note', pa.string())
    ],
    'movie_keyword': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('keyword_id', pa.int32())
    ],
    'movie_link': [
        ('id', pa.int32()), ('movie_id', pa.int32()), ('linked_movie_id', pa.int32()),
        ('link_type_id', pa.int32())
    ],
    'name': [
        ('id', pa.int32()), ('name', pa.string()), ('imdb_index', pa.string()),
        ('imdb_id', pa.int32()), ('gender', pa.string()), ('name_pcode_cf', pa.string()),
        ('name_pcode_nf', pa.string()), ('surname_pcode', pa.string()), ('md5sum', pa.string())
    ],
    'person_info': [
        ('id', pa.int32())
    ],
    'role_type': [
        ('id', pa.int32()), ('role', pa.string())
    ],
    'title': [
        ('id', pa.int32()), ('title', pa.string()), ('imdb_index', pa.string()),
        ('kind_id', pa.int32()), ('production_year', pa.int32()), ('imdb_id', pa.int32()),
        ('phonetic_code', pa.string()), ('episode_of_id', pa.int32()), ('season_nr', pa.int32()),
        ('episode_nr', pa.int32()), ('series_years', pa.string()), ('md5sum', pa.string())
    ],
}

def convert_column_type(column, target_type):
    """Convert a column to the target type, handling nulls and conversion errors"""
    if pa.types.is_integer(target_type):
        # Convert string to integer, handling empty strings and nulls
        # Use PyArrow compute functions for better memory efficiency
        import pyarrow.compute as pc
        
        # Handle nulls and empty strings
        is_null_or_empty = pc.or_(
            pc.is_null(column),
            pc.equal(column, '')
        )
        
        # Try to cast, replacing invalid values with null
        try:
            # Cast to int, this will fail on non-numeric strings
            result = pc.cast(column, target_type, safe=False)
            return result
        except:
            # Fall back to slower pandas conversion for problematic data
            import pandas as pd
            series = column.to_pandas()
            def convert_to_int(val):
                if val is None or val == '' or val == 'NULL':
                    return None
                try:
                    return int(val)
                except (ValueError, TypeError):
                    return None
            converted = series.apply(convert_to_int)
            return pa.array(converted, type=target_type)
    else:
        # For string types, just ensure it's the right type
        return column.cast(target_type, safe=False)

def rename_and_convert_parquet(parquet_path, schema_def):
    """Rename columns and convert types in a Parquet file"""
    # Read the Parquet file
    table = pq.read_table(parquet_path)
    
    # Get current number of columns
    current_cols = len(table.schema)
    expected_cols = len(schema_def)
    
    if current_cols != expected_cols:
        print(f"  WARNING: Column count mismatch! File has {current_cols} columns, expected {expected_cols}")
        print(f"  Using only first {min(current_cols, expected_cols)} columns")
        schema_def = schema_def[:current_cols]
    
    # Convert and rename columns
    new_arrays = []
    new_fields = []
    
    for i, (col_name, col_type) in enumerate(schema_def):
        if i < len(table.columns):
            original_column = table.column(i)
            
            # Convert type if needed
            if original_column.type != col_type:
                try:
                    converted_column = convert_column_type(original_column, col_type)
                    new_arrays.append(converted_column)
                except Exception as e:
                    print(f"  WARNING: Could not convert column {i} to {col_type}: {e}")
                    new_arrays.append(original_column)
            else:
                new_arrays.append(original_column)
            
            new_fields.append(pa.field(col_name, col_type))
    
    new_schema = pa.schema(new_fields)
    
    # Create new table with renamed and converted columns
    renamed_table = pa.Table.from_arrays(new_arrays, schema=new_schema)
    
    # Write back to the same file
    pq.write_table(renamed_table, parquet_path)
    
    print(f"  Renamed and converted {len(schema_def)} columns")

def main():
    parquet_dir = '/data/imdb/parquet'
    
    print(f"Processing IMDB Parquet files in {parquet_dir}...\n")
    
    for table_name, schema_def in table_schemas.items():
        parquet_file = os.path.join(parquet_dir, f'{table_name}.parquet')
        
        if not os.path.exists(parquet_file):
            print(f"⚠️  {table_name}.parquet not found, skipping...")
            continue
        
        print(f"📝 Processing {table_name}.parquet...")
        col_names = [name for name, _ in schema_def]
        col_types = [str(typ) for _, typ in schema_def]
        print(f"  Expected columns: {', '.join([f'{n}:{t}' for n, t in zip(col_names, col_types)])}")
        
        try:
            rename_and_convert_parquet(parquet_file, schema_def)
            print(f"✅ Successfully processed {table_name}.parquet\n")
        except Exception as e:
            print(f"❌ Error processing {table_name}.parquet: {e}\n")
            import traceback
            traceback.print_exc()
    
    print("\n" + "="*60)
    print("Verification:")
    print("="*60 + "\n")
    
    # Verify the changes
    for table_name in table_schemas.keys():
        parquet_file = os.path.join(parquet_dir, f'{table_name}.parquet')
        if os.path.exists(parquet_file):
            schema = pq.read_schema(parquet_file)
            print(f"{table_name}: {', '.join([f'{f.name}:{f.type}' for f in schema])}")

if __name__ == '__main__':
    main()
